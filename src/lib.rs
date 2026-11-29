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
type EntryCallback = unsafe extern "C" fn(*mut std::ffi::c_void,*const u16,*const u16,u32,u64,i64);
#[no_mangle]
pub unsafe extern "C" fn rf_list(p:*const u16, hidden:i32, cb:EntryCallback, ctx:*mut std::ffi::c_void, err:*mut u16, cap:usize)->i32 {
    report(err,cap,||{
        for entry in fs::read_dir(path(p)?)? {
            let entry=entry?;
            let name=entry.file_name();
            let m=fs::symlink_metadata(entry.path())?;
            let attr=m.file_attributes();
            if hidden==0 && (attr&6!=0 || name.to_string_lossy().starts_with('.')) { continue; }
            let dir=attr&0x10!=0;
            let flags=(dir as u32) | (((attr&REPARSE!=0) as u32)<<1);
            let modified=m.modified().ok().and_then(|t|t.duration_since(std::time::UNIX_EPOCH).ok()).map(|d|d.as_secs() as i64).unwrap_or(0);
            let w=wide(&name); let full=wide(entry.path().as_os_str());
            cb(ctx,w.as_ptr(),full.as_ptr(),flags,if dir {0}else{m.len()},modified);
        } Ok(())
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
    #[test] fn copy_move_no_overwrite() {
        let dir=std::env::temp_dir().join(format!("rusfile-test-{}",std::process::id()));
        fs::create_dir(&dir).unwrap();let a=dir.join("a");let b=dir.join("b");let c=dir.join("c");
        fs::write(&a,b"hello").unwrap();operate(1,&a,Some(&b)).unwrap();assert!(operate(1,&a,Some(&b)).is_err());
        operate(2,&b,Some(&c)).unwrap();assert!(!b.exists());assert_eq!(fs::read(&c).unwrap(),b"hello");
        assert!(operate(1,&dir,Some(&dir.join("recursive"))).is_err());
        operate(3,&dir,None).unwrap();
    }
}
