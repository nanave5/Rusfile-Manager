//! Rust filesystem backend. All FFI strings are NUL-terminated UTF-16.
use std::{ffi::{OsStr, OsString}, fs, io::{self, Error, ErrorKind}, os::windows::{ffi::{OsStrExt, OsStringExt}, fs::MetadataExt}, path::{Path, PathBuf}, panic::{catch_unwind, AssertUnwindSafe}};
const REPARSE: u32 = 0x400;
fn invalid(s: &str) -> Error { Error::new(ErrorKind::InvalidInput, s) }
fn wide(s: &OsStr) -> Vec<u16> { s.encode_wide().chain(Some(0)).collect() }
unsafe fn path(p: *const u16) -> io::Result<PathBuf> {
    if p.is_null() { return Err(invalid("Caminho ausente")); }
    let mut n = 0;
    while n < 32768 && *p.add(n) != 0 { n += 1; }
    if n == 32768 || n == 0 { return Err(invalid("Caminho inválido")); }
    Ok(PathBuf::from(OsString::from_wide(std::slice::from_raw_parts(p,n))))
}
unsafe fn report(buf: *mut u16, cap: usize, f: impl FnOnce() -> io::Result<()>) -> i32 {
    let r = catch_unwind(AssertUnwindSafe(f));
    let msg = match r { Ok(Ok(())) => String::new(), Ok(Err(e)) => e.to_string(), Err(_) => "Erro interno do núcleo Rust".into() };
    if !buf.is_null() && cap > 0 {
        let text: Vec<u16> = msg.encode_utf16().take(cap-1).collect();
        std::ptr::copy_nonoverlapping(text.as_ptr(),buf,text.len()); *buf.add(text.len()) = 0;
    }
    if msg.is_empty() { 0 } else { 1 }
}
type EntryCallback = unsafe extern "C" fn(*mut std::ffi::c_void,*const u16,u32,u64,i64);
type ContinueCallback = unsafe extern "C" fn(*mut std::ffi::c_void)->i32;

// WIN32_FIND_DATAW layout from the Windows SDK (no extra runtime DLLs).
#[repr(C)]
struct FileTime { low: u32, high: u32 }
#[repr(C)]
struct FindData {
    attributes: u32,
    creation: FileTime, access: FileTime, write: FileTime,
    size_high: u32, size_low: u32,
    reserved0: u32, reserved1: u32,
    name: [u16; 260], alternate: [u16; 14],
}
type Handle = *mut std::ffi::c_void;
const INVALID_HANDLE: Handle = -1isize as Handle;
const INVALID_ATTRIBUTES: u32 = u32::MAX;
const DIRECTORY: u32 = 0x10;
#[link(name="kernel32")]
extern "system" {
    fn GetLogicalDrives() -> u32;
    fn FindFirstFileW(pattern: *const u16, data: *mut FindData) -> Handle;
    fn FindNextFileW(handle: Handle, data: *mut FindData) -> i32;
    fn FindClose(handle: Handle) -> i32;
    fn GetFileAttributesW(path: *const u16) -> u32;
    fn GetDiskFreeSpaceExW(path: *const u16, available: *mut u64, total: *mut u64, free: *mut u64) -> i32;
}
struct FindGuard(Handle);
impl Drop for FindGuard { fn drop(&mut self) { unsafe { FindClose(self.0); } } }
fn unix_seconds(t: &FileTime) -> i64 {
    let ticks = ((t.high as u64) << 32) | t.low as u64;
    if ticks == 0 { 0 } else { (ticks / 10_000_000) as i64 - 11_644_473_600 }
}
#[no_mangle]
pub extern "C" fn rf_drives() -> u32 { unsafe { GetLogicalDrives() } }
#[no_mangle]
pub unsafe extern "C" fn rf_disk_free(p:*const u16, available:*mut u64)->i32 {
    if available.is_null() { return 1; }
    report(std::ptr::null_mut(),0,||{
        let p=path(p)?;
        let w=wide(p.as_os_str());
        let mut bytes=0u64;
        if GetDiskFreeSpaceExW(w.as_ptr(), &mut bytes, std::ptr::null_mut(), std::ptr::null_mut()) == 0 {
            return Err(Error::last_os_error());
        }
        *available=bytes;
        Ok(())
    })
}
#[no_mangle]
pub unsafe extern "C" fn rf_list(p:*const u16, hidden:i32, cb:EntryCallback, keep_going:ContinueCallback, ctx:*mut std::ffi::c_void, err:*mut u16, cap:usize)->i32 {
    report(err,cap,||{
        if keep_going(ctx)==0 {return Ok(());}
        let dir=path(p)?;
        if !dir.is_absolute() { return Err(invalid("Use um caminho absoluto")); }
        let pattern=wide(dir.join("*").as_os_str());
        let mut data:FindData=std::mem::zeroed();
        let handle=FindFirstFileW(pattern.as_ptr(),&mut data);
        if handle==INVALID_HANDLE {
            let e=Error::last_os_error();
            // A wildcard can return FILE_NOT_FOUND for an empty directory.
            // Verify only here; some Wine drive roots reject attribute queries.
            if e.raw_os_error()==Some(2) {
                let root=wide(dir.as_os_str());
                let attr=GetFileAttributesW(root.as_ptr());
                if attr!=INVALID_ATTRIBUTES && attr&DIRECTORY!=0 { return Ok(()); }
            }
            return Err(e);
        }
        let _guard=FindGuard(handle);
        loop {
            if keep_going(ctx)==0 {return Ok(());}
            let n=data.name.iter().position(|&c|c==0).unwrap_or(data.name.len());
            let name=&data.name[..n];
            let attr=data.attributes;
            let special=name==[46] || name==[46,46];
            let invisible=hidden==0 && (attr&6!=0 || name.first()==Some(&46));
            if !name.is_empty() && n<data.name.len() && !special && !invisible {
                let is_dir=attr&DIRECTORY!=0;
                let flags=(is_dir as u32) | (((attr&REPARSE!=0) as u32)<<1);
                let bytes=((data.size_high as u64)<<32)|data.size_low as u64;
                // Never reopen/stat each item: an inaccessible or dangling link
                // must not abort listing its siblings.
                cb(ctx,data.name.as_ptr(),flags,if is_dir {0}else{bytes},unix_seconds(&data.write));
            }
            if keep_going(ctx)==0 {return Ok(());}
            if FindNextFileW(handle,&mut data)==0 {
                let e=Error::last_os_error();
                if e.raw_os_error()==Some(18) { return Ok(()); } // NO_MORE_FILES
                return Err(e); // Keep entries already delivered; report partial enumeration.
            }
        }
    })
}
fn exists(p:&Path)->io::Result<bool> {match fs::symlink_metadata(p){Ok(_)=>Ok(true),Err(e) if e.kind()==ErrorKind::NotFound=>Ok(false),Err(e)=>Err(e)}}
fn new_destination(p:&Path)->io::Result<()> {if exists(p)? {Err(Error::new(ErrorKind::AlreadyExists,"Já existe um item no destino; nada será sobrescrito"))}else{Ok(())}}
fn protect_root(p:&Path)->io::Result<()> { if !p.is_absolute() || p.file_name().is_none() {Err(invalid("Operação não permitida na raiz"))}else{Ok(())} }
fn key(p:&Path)->Vec<String> {p.components().map(|c|c.as_os_str().to_string_lossy().to_lowercase()).collect()}
fn check_target(src:&Path,dst:&Path)->io::Result<()> {
    protect_root(src)?; protect_root(dst)?; new_destination(dst)?;
    let s=key(&fs::canonicalize(src)?);
    let parent=dst.parent().ok_or_else(||invalid("Destino inválido"))?;
    let d=key(&fs::canonicalize(parent)?);
    if d.starts_with(&s) {return Err(invalid("O destino está dentro da origem"));} Ok(())
}
fn copy_item(src:&Path,dst:&Path)->io::Result<()> {
    let m=fs::symlink_metadata(src)?;
    if m.file_attributes()&REPARSE!=0 {return Err(invalid("Cópia de links e junctions não suportada"));}
    if m.is_dir() {fs::create_dir(dst)?; for e in fs::read_dir(src)? {let e=e?;copy_item(&e.path(),&dst.join(e.file_name()))?;} }
    else {let mut input=fs::File::open(src)?;let mut output=fs::OpenOptions::new().write(true).create_new(true).open(dst)?;io::copy(&mut input,&mut output)?;output.sync_all()?;}
    Ok(())
}
fn remove_item(p:&Path)->io::Result<()> {
    let m=fs::symlink_metadata(p)?; let attr=m.file_attributes();
    if attr&REPARSE!=0 {return if attr&0x10!=0 {fs::remove_dir(p)}else{fs::remove_file(p)};}
    if m.is_dir() {fs::remove_dir_all(p)}else{fs::remove_file(p)}
}
#[link(name="kernel32")]
extern "system" {fn MoveFileW(src:*const u16,dst:*const u16)->i32;}
fn rename_no_replace(src:&Path,dst:&Path)->io::Result<()> {
    let a=wide(src.as_os_str());let b=wide(dst.as_os_str());
    if unsafe{MoveFileW(a.as_ptr(),b.as_ptr())}!=0 {Ok(())}else{Err(Error::last_os_error())}
}
fn operate(op:u32,src:&Path,dst:Option<&Path>)->io::Result<()> {
    match op {
        1|2|5=>{let dst=dst.ok_or_else(||invalid("Destino ausente"))?;check_target(src,dst)?;
            if op==1 {copy_item(src,dst)} else {match rename_no_replace(src,dst) {Err(e) if op==2 && e.raw_os_error()==Some(17)=>{copy_item(src,dst)?;remove_item(src)},r=>r}}},
        3=>{protect_root(src)?;remove_item(src)},
        4=>{protect_root(src)?;fs::create_dir(src)},
        _=>Err(invalid("Operação desconhecida")),
    }
}
#[no_mangle]
pub unsafe extern "C" fn rf_operation(op:u32,src:*const u16,dst:*const u16,err:*mut u16,cap:usize)->i32 {
    report(err,cap,||{let src=path(src)?;let dst=if dst.is_null(){None}else{Some(path(dst)?)};operate(op,&src,dst.as_deref())})
}
#[cfg(test)]
mod tests {
    use super::*;
    unsafe extern "C" fn collect(ctx:*mut std::ffi::c_void,n:*const u16,flags:u32,size:u64,_t:i64) {
        let mut len=0; while *n.add(len)!=0 { len+=1; }
        let items=&mut *(ctx as *mut Vec<(String,u32,u64)>);
        items.push((String::from_utf16_lossy(std::slice::from_raw_parts(n,len)),flags,size));
    }
    unsafe extern "C" fn always_continue(_: *mut std::ffi::c_void)->i32 {1}
    unsafe extern "C" fn stop_after_one(ctx: *mut std::ffi::c_void)->i32 {((&*(ctx as *const Vec<(String,u32,u64)>)).is_empty()) as i32}
    fn list(dir:&Path,hidden:i32)->io::Result<Vec<(String,u32,u64)>> {
        let mut entries=Vec::new(); let mut err=[0u16;1024];
        let w=wide(dir.as_os_str());
        let rc=unsafe {rf_list(w.as_ptr(),hidden,collect,always_continue,(&mut entries as *mut Vec<(String,u32,u64)>).cast(),err.as_mut_ptr(),err.len())};
        if rc==0 {Ok(entries)} else {Err(invalid(&String::from_utf16_lossy(&err[..err.iter().position(|&c|c==0).unwrap_or(err.len())])))}
    }
    #[test] fn native_directory_enumeration() {
        assert_eq!(std::mem::size_of::<FindData>(),592);
        let dir=std::env::temp_dir().join(format!("rusfile-list-test-{}",std::process::id()));
        fs::create_dir(&dir).unwrap();
        assert!(list(&dir,1).unwrap().is_empty());
        fs::write(dir.join("ação.txt"),b"abc").unwrap();
        fs::write(dir.join(".hidden"),b"x").unwrap();
        fs::create_dir(dir.join("subdir")).unwrap();
        let mut canceled=Vec::<(String,u32,u64)>::new();let mut err=[0u16;1024];let path=wide(dir.as_os_str());
        assert_eq!(unsafe {rf_list(path.as_ptr(),1,collect,stop_after_one,(&mut canceled as *mut Vec<(String,u32,u64)>).cast(),err.as_mut_ptr(),err.len())},0);
        assert_eq!(canceled.len(),1);
        let visible=list(&dir,0).unwrap();
        assert!(visible.contains(&("ação.txt".into(),0,3)));
        assert!(visible.contains(&("subdir".into(),1,0)));
        assert!(!visible.iter().any(|e|e.0==".hidden"));
        assert!(list(&dir,1).unwrap().iter().any(|e|e.0==".hidden"));
        assert!(list(&dir.join("missing"),1).is_err());
        let mut free=0;let w=wide(dir.as_os_str());
        assert_eq!(unsafe{rf_disk_free(w.as_ptr(),&mut free)},0);
        assert_ne!(rf_drives(),0);
        fs::remove_dir_all(dir).unwrap();
    }
    #[test] fn native_drive_root() {
        let dir=std::env::temp_dir();
        let root=dir.ancestors().last().unwrap();
        assert!(list(root,1).is_ok(),"root: {:?}",root);
    }
    #[test] fn copy_move_no_overwrite() {
        let dir=std::env::temp_dir().join(format!("rusfile-test-{}",std::process::id()));
        fs::create_dir(&dir).unwrap();let a=dir.join("a");let b=dir.join("b");let c=dir.join("c");
        fs::write(&a,b"hello").unwrap();operate(1,&a,Some(&b)).unwrap();assert!(operate(1,&a,Some(&b)).is_err());
        operate(2,&b,Some(&c)).unwrap();assert!(!b.exists());assert_eq!(fs::read(&c).unwrap(),b"hello");
        assert!(operate(1,&dir,Some(&dir.join("recursive"))).is_err());
        operate(3,&dir,None).unwrap();
    }
}
