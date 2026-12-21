use std::ffi::{c_char, CStr, CString};
use std::ptr;

// Input lives through the call. The returned allocation belongs to diagram_free.
#[no_mangle]
pub unsafe extern "C" fn diagram_render(source: *const c_char) -> *mut c_char {
    render(source, false)
}

#[no_mangle]
pub unsafe extern "C" fn diagram_render_light(source: *const c_char) -> *mut c_char {
    render(source, true)
}

unsafe fn render(source: *const c_char, light: bool) -> *mut c_char {
    if source.is_null() {
        return ptr::null_mut();
    }
    std::panic::catch_unwind(|| {
        let text = CStr::from_ptr(source).to_str().ok()?;
        use mermaid_rs_renderer::{render_with_options, RenderOptions, Theme};
        let mut theme = if light { Theme::modern() } else { Theme {
            background: "#000000".into(),
            primary_color: "#141414".into(),
            primary_border_color: "#5aa4ae".into(),
            primary_text_color: "#ffffff".into(),
            text_color: "#ffffff".into(),
            line_color: "#88abda".into(),
            edge_label_background: "#141414".into(),
            cluster_background: "#141414".into(),
            cluster_border: "#383838".into(),
            ..Theme::dark()
        }};
        theme.background = "none".into();
        theme.primary_color = "none".into();
        theme.edge_label_background = "none".into();
        theme.cluster_background = "none".into();
        let svg = render_with_options(text, RenderOptions { theme, ..Default::default() }).ok()?;
        Some(CString::new(svg).ok()?.into_raw())
    })
    .ok()
    .flatten()
    .unwrap_or(ptr::null_mut())
}

#[no_mangle]
pub unsafe extern "C" fn diagram_free(p: *mut c_char) {
    if !p.is_null() {
        drop(CString::from_raw(p));
    }
}

#[test]
fn flowchart() {
    unsafe {
        let svg = diagram_render(c"flowchart LR\nA-->B".as_ptr());
        assert!(!svg.is_null());
        assert!(CStr::from_ptr(svg).to_str().unwrap().contains("<svg"));
        diagram_free(svg);
    }
}
