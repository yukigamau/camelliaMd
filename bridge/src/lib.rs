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
        use mermaid_rs_renderer::{parse_mermaid_strict, compute_layout, render_svg, NodeShape, RenderOptions, Theme};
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
        theme.font_family = "Microsoft YaHei UI".into();
        theme.font_size = 16.0;
        theme.primary_color = if light {"#fff3f7"} else {"#302631"}.into();
        theme.primary_border_color = if light {"#b94972"} else {"#f486a5"}.into();
        theme.primary_text_color = if light {"#243342"} else {"#f5edf2"}.into();
        theme.text_color = theme.primary_text_color.clone();
        theme.line_color = if light {"#62718a"} else {"#b4adbe"}.into();
        theme.edge_label_background = if light {"#f3f6fa"} else {"#202026"}.into();
        theme.cluster_background = "none".into();
        let mut options = RenderOptions { theme, ..Default::default() };
        options.layout.node_spacing = 36.0;
        options.layout.rank_spacing = 42.0;
        options.layout.node_padding_x = 24.0;
        options.layout.node_padding_y = 9.0;
        options.layout.label_line_height = 1.28;
        options.layout.max_label_width_chars = 14;
        let mut parsed = parse_mermaid_strict(text).ok()?;
        // A diamond is square in the renderer. Lay out long CJK decision labels
        // on balanced lines to prevent a long sentence from becoming a huge diamond.
        // Only the parsed graph is changed, never the Markdown source.
        for node in parsed.graph.nodes.values_mut() {
            if node.shape != NodeShape::Diamond { continue; }
            let chars: Vec<char> = node.label.chars().collect();
            if chars.len() > 9 && chars.iter().all(|c| matches!(*c, '\u{3400}'..='\u{9fff}' | '\u{3000}'..='\u{303f}' | '\u{ff00}'..='\u{ffef}')) {
                let rows = chars.len().div_ceil(9);
                let width = chars.len().div_ceil(rows);
                node.label = chars.chunks(width).map(|part| part.iter().collect::<String>()).collect::<Vec<_>>().join("<br/>");
            }
        }
        let layout = compute_layout(&parsed.graph, &options.theme, &options.layout);
        let svg = render_svg(&layout, &options.theme, &options.layout);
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
