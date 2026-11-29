#![allow(non_snake_case, dead_code)]
use std::ffi::c_void;
pub type H = isize;
pub type W = usize;
pub type L = isize;
pub type U = u32;
#[repr(C)] #[derive(Default,Clone,Copy)] pub struct Point {pub x:i32,pub y:i32}
#[repr(C)] #[derive(Default)] pub struct Rect {pub left:i32,pub top:i32,pub right:i32,pub bottom:i32}
#[repr(C)] pub struct Msg {pub hwnd:H,pub message:U,pub wparam:W,pub lparam:L,pub time:U,pub pt:Point,pub private:U}
#[repr(C)] pub struct WndClass {pub style:U,pub proc:Option<unsafe extern "system" fn(H,U,W,L)->L>,pub cls:i32,pub wnd:i32,pub instance:H,pub icon:H,pub cursor:H,pub brush:H,pub menu:*const u16,pub name:*const u16}
#[repr(C)] pub struct InitControls {pub size:U,pub classes:U}
#[repr(C)] pub struct Notify {pub hwnd:H,pub id:W,pub code:U}
#[repr(C)] pub struct LvItem {pub mask:U,pub item:i32,pub sub:i32,pub state:U,pub state_mask:U,pub text:*mut u16,pub text_max:i32,pub image:i32,pub param:L,pub indent:i32,pub group:i32,pub columns:U,pub column_ptr:*mut U,pub fmt:*mut i32,pub group_index:i32}
#[repr(C)] pub struct LvColumn {pub mask:U,pub fmt:i32,pub width:i32,pub text:*mut u16,pub text_max:i32,pub sub:i32,pub image:i32,pub order:i32,pub min_width:i32,pub default_width:i32,pub ideal_width:i32}
#[repr(C)] pub struct LvDisplay {pub hdr:Notify,pub item:LvItem}
#[repr(C)] pub struct FileInfo {pub icon:H,pub index:i32,pub attrs:U,pub display:[u16;260],pub kind:[u16;80]}
#[repr(C)] pub struct FileOp {pub hwnd:H,pub func:U,pub from:*const u16,pub to:*const u16,pub flags:u16,pub aborted:i32,pub mappings:H,pub title:*const u16}
pub const WS_CHILD:U=0x40000000; pub const WS_VISIBLE:U=0x10000000; pub const WS_TABSTOP:U=0x10000; pub const WS_BORDER:U=0x800000; pub const WS_OVERLAPPEDWINDOW:U=0x00cf0000; pub const WS_CLIPCHILDREN:U=0x02000000;
pub const WM_CREATE:U=1; pub const WM_DESTROY:U=2; pub const WM_SIZE:U=5; pub const WM_COMMAND:U=0x111; pub const WM_NOTIFY:U=0x4e; pub const WM_SETFONT:U=0x30; pub const WM_KEYDOWN:U=0x100; pub const WM_APP:U=0x8000;
pub const LVM:U=0x1000; pub const LB_ADDSTRING:U=0x180; pub const LB_RESETCONTENT:U=0x184; pub const LB_GETCURSEL:U=0x188;
pub fn wide(s:&str)->Vec<u16>{s.encode_utf16().chain(Some(0)).collect()}
pub fn low(x:usize)->u32{(x&0xffff) as u32} pub fn high(x:usize)->u32{((x>>16)&0xffff) as u32}
#[link(name="user32")] extern "system" {
 pub fn RegisterClassW(c:*const WndClass)->u16;
 pub fn CreateWindowExW(ex:U,class:*const u16,name:*const u16,style:U,x:i32,y:i32,w:i32,h:i32,parent:H,menu:H,inst:H,param:*mut c_void)->H;
 pub fn DefWindowProcW(h:H,m:U,w:W,l:L)->L; pub fn DestroyWindow(h:H)->i32;
 pub fn ShowWindow(h:H,cmd:i32)->i32; pub fn UpdateWindow(h:H)->i32;
 pub fn GetMessageW(msg:*mut Msg,h:H,min:U,max:U)->i32; pub fn TranslateMessage(msg:*const Msg)->i32; pub fn DispatchMessageW(msg:*const Msg)->L;
 pub fn PostQuitMessage(code:i32); pub fn PostMessageW(h:H,m:U,w:W,l:L)->i32; pub fn SendMessageW(h:H,m:U,w:W,l:L)->L;
 pub fn SetWindowTextW(h:H,s:*const u16)->i32; pub fn GetWindowTextLengthW(h:H)->i32; pub fn GetWindowTextW(h:H,s:*mut u16,n:i32)->i32;
 pub fn GetClientRect(h:H,r:*mut Rect)->i32; pub fn MoveWindow(h:H,x:i32,y:i32,w:i32,hh:i32,repaint:i32)->i32;
 pub fn LoadCursorW(inst:H,name:*const u16)->H; pub fn LoadIconW(inst:H,name:*const u16)->H;
 pub fn GetFocus()->H; pub fn SetFocus(h:H)->H; pub fn GetParent(h:H)->H; pub fn GetKeyState(k:i32)->i16;
 pub fn MessageBoxW(h:H,text:*const u16,title:*const u16,flags:U)->i32;
 pub fn CreatePopupMenu()->H; pub fn AppendMenuW(menu:H,flags:U,id:W,text:*const u16)->i32; pub fn DestroyMenu(menu:H)->i32;
 pub fn TrackPopupMenu(menu:H,flags:U,x:i32,y:i32,reserved:i32,h:H,r:*const Rect)->U; pub fn GetCursorPos(p:*mut Point)->i32;
 pub fn SetProcessDPIAware()->i32; pub fn GetWindowLongW(h:H,index:i32)->i32; pub fn SetWindowLongW(h:H,index:i32,value:i32)->i32;
}
#[link(name="kernel32")] extern "system" {pub fn GetModuleHandleW(s:*const u16)->H;pub fn GetLogicalDrives()->U;}
#[link(name="gdi32")] extern "system" {pub fn GetStockObject(i:i32)->H;}
#[link(name="comctl32")] extern "system" {pub fn InitCommonControlsEx(c:*const InitControls)->i32;}
#[link(name="shell32")] extern "system" {pub fn ShellExecuteW(h:H,op:*const u16,file:*const u16,args:*const u16,dir:*const u16,show:i32)->H; pub fn SHGetFileInfoW(path:*const u16,attrs:U,info:*mut FileInfo,size:U,flags:U)->W; pub fn SHFileOperationW(op:*mut FileOp)->i32;}
#[link(name="ole32")] extern "system" {pub fn CoInitializeEx(reserved:*mut c_void,flags:U)->i32;pub fn CoUninitialize();}
