use std::ffi::{c_char, CStr, CString};
use std::ptr;

// Input lives through the call. The returned allocation belongs to diagram_free.
#[no_mangle]
pub unsafe extern "C" fn diagram_render(source: *const c_char) -> *mut c_char
{
	render(source, false)
}

#[no_mangle]
pub unsafe extern "C" fn diagram_render_light(source: *const c_char) -> *mut c_char
{
	render(source, true)
}

unsafe fn render(source: *const c_char, light: bool) -> *mut c_char
{
	if source.is_null()
	{
		return ptr::null_mut();
	}
	std::panic::catch_unwind(||
	{
		let text = CStr::from_ptr(source).to_str().ok()?;
		use mermaid_rs_renderer::{parse_mermaid_strict, compute_layout, render_svg, NodeShape, RenderOptions, Theme};
		let mut theme = if light { Theme::modern() } else { Theme
		{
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
		let mut options = RenderOptions { theme, ..Default::default() };
		options.layout.node_spacing=70.;
		options.layout.rank_spacing=72.;
		let mut parsed = parse_mermaid_strict(text).ok()?;
		// A diamond is square in the renderer. Lay out long CJK decision labels
		// on balanced lines to prevent a long sentence from becoming a huge diamond.
		// Only the parsed graph is changed, never the Markdown source.
		for node in parsed.graph.nodes.values_mut()
		{
			if node.shape != NodeShape::Diamond { continue; }
			let chars: Vec<char> = node.label.chars().collect();
			if chars.len() > 9 && chars.iter().all(|c| matches!(*c, '\u{3400}'..='\u{9fff}' | '\u{3000}'..='\u{303f}' | '\u{ff00}'..='\u{ffef}'))
			{
				let rows = chars.len().div_ceil(9);
				let width = chars.len().div_ceil(rows);
				node.label = chars.chunks(width).map(|part| part.iter().collect::<String>()).collect::<Vec<_>>().join("<br/>");
			}
		}
		let mut layout = compute_layout(&parsed.graph, &options.theme, &options.layout);
		let vertical=text.split_whitespace().nth(1).is_some_and(|d|matches!(d.trim_end_matches(';'),"TB"|"TD"));
		let curves = if vertical {branch_curves(&mut layout)}else{vec![]};
		let mut svg = render_svg(&layout, &options.theme, &options.layout);
		if layout.kind == mermaid_rs_renderer::DiagramKind::Flowchart
		{
			spline_edges(&mut svg, &layout, &curves);
		}
		Some(CString::new(svg).ok()?.into_raw())
	})
	.ok()
	.flatten()
	.unwrap_or(ptr::null_mut())
}

#[no_mangle]
pub unsafe extern "C" fn diagram_free(p: *mut c_char)
{
	if !p.is_null()
	{
		drop(CString::from_raw(p));
	}
}

#[test]
fn flowchart()
{
	unsafe
	{
		let svg = diagram_render(c"flowchart LR\nA-->B".as_ptr());
		assert!(!svg.is_null());
		assert!(CStr::from_ptr(svg).to_str().unwrap().contains("<svg"));
		diagram_free(svg);
	}
}

// Keep the router's obstacle choices and the renderer's marker IDs/styles.
// Replace only geometry in the generated edge elements, from back to front.
fn spline_edges(svg: &mut String, layout: &mermaid_rs_renderer::Layout, curves: &[Option<String>])
{
	let mut changes = Vec::new();
	let mut offset = 0;
	for (id, edge) in layout.edges.iter().enumerate()
	{
		if edge.points.len() < 3
		{
			continue;
		}
		let key = format!("<path id=\"edge-{id}\" ");
		let Some(start) = svg[offset..].find(&key).map(|i| i + offset) else
		{
			continue;
		};
		let Some(tag) = svg[start..].split_once('>').map(|p| p.0) else
		{
			break;
		};
		let Some(i) = tag.find(" d=\"") else { continue };
		let begin = start + i + 4;
		let Some(end) = svg[begin..].find('"').map(|n| n + begin) else
		{
			break;
		};
		offset = end;
		if let Some(Some(path)) = curves.get(id)
		{
			changes.push((begin..end, path.clone()));
			continue;
		}
		// Tighten the spline near obstacles. Test against the actual diamond
		// or ellipse, not the empty corners of its bounding rectangle.
		let blocked = |x: f32, y: f32|
		{
			layout.nodes.values().any(|n|
			{
				let dx = (2. * (x - n.x) - n.width).abs() / n.width;
				let dy = (2. * (y - n.y) - n.height).abs() / n.height;
				match n.shape
				{
					mermaid_rs_renderer::NodeShape::Diamond => dx + dy < 0.995,
					mermaid_rs_renderer::NodeShape::Circle => dx * dx + dy * dy < 0.99,
					_ => dx < 0.995 && dy < 0.995,
				}
			})
		};
		// Remove unnecessary doglegs before fitting a curve. Retain the two
		// port directions, label anchors and self-loop routes.
		let mut route = edge.points.clone();
		if edge.from != edge.to && edge.label.is_none() && route.len() <= 128
		{
			let mut i = 1;
			while i + 2 < route.len()
			{
				let a = route[i];
				for j in (i + 2..route.len() - 1).rev()
				{
					let b = route[j];
					let (dx, dy) = (b.0 - a.0, b.1 - a.1);
					let len = dx.hypot(dy);
					if len < 1.
					{
						continue;
					}
					let steps = ((len / 3.).ceil() as usize).clamp(4, 256);
					let clear = (0..=steps).all(|k|
					{
						let t = k as f32 / steps as f32;
						[-4., 0., 4.].into_iter().all(|d|
						{
							!blocked(a.0 + t * dx - d * dy / len, a.1 + t * dy + d * dx / len)
						})
					});
					if clear
					{
						route.drain(i + 1..j);
						break;
					}
				}
				i += 1;
			}
		}
		// The arrow head is oriented from the router's final segment. Keep the
		// curve's end tangents on those same port directions so the strokes
		// leave and enter nodes straight instead of kinking into the arrow.
		if let Some(path) = [route.as_slice(), edge.points.as_slice()]
			.into_iter()
			.find_map(|points|
			{
				[44., 28., 16., 8., 3.]
					.into_iter()
					.find_map(|radius| rounded_route(points, radius, &blocked))
			})
		{
			changes.push((begin..end, path));
		};
	}
	for (range, path) in changes.into_iter().rev()
	{
		svg.replace_range(range, &path);
	}
}

fn rounded_route(
	route: &[(f32, f32)],
	radius: f32,
	blocked: &impl Fn(f32, f32) -> bool,
) -> Option<String>
{
	use std::fmt::Write;
	let mut points = route.to_vec();
	points.dedup_by(|a, b| (a.0 - b.0).hypot(a.1 - b.1) < 0.01);
	if points.len() < 3
	{
		return None;
	}
	// Trim only the corners. Straight runs stay straight, and both
	// ends retain the router's port direction without spline overshoot.
	let mut path = format!("M {:.3},{:.3}", points[0].0, points[0].1);
	for p in points.windows(3)
	{
		let (a, b, c) = (p[0], p[1], p[2]);
		let trim = |v: (f32, f32)|
		{
			let (x, y) = (v.0 - b.0, v.1 - b.1);
			let t = (radius / x.hypot(y)).min(0.48);
			(b.0 + x * t, b.1 + y * t)
		};
		let (u, v) = (trim(a), trim(c));
		for i in 1..12
		{
			let t = i as f32 / 12.;
			let q = 1. - t;
			if blocked(
				q * q * u.0 + 2. * q * t * b.0 + t * t * v.0,
				q * q * u.1 + 2. * q * t * b.1 + t * t * v.1,
			)
			{
				return None;
			}
		}
		write!(
			path,
			" L {:.3},{:.3} C {:.3},{:.3} {:.3},{:.3} {:.3},{:.3}",
			u.0,
			u.1,
			(u.0 + 2. * b.0) / 3.,
			(u.1 + 2. * b.1) / 3.,
			(v.0 + 2. * b.0) / 3.,
			(v.1 + 2. * b.1) / 3.,
			v.0,
			v.1
		)
		.ok()?;
	}
	let last = points.last()?;
	write!(path, " L {:.3},{:.3}", last.0, last.1).ok()?;
	Some(path)
}

#[test]
fn branch_uses_cubics()
{
	unsafe
	{
		let svg = diagram_render(c"flowchart TD\nA[开始]-->B{判断}\nA-->C{检查}\nB-->D[完成]\nC-->D\nA-->D\nD-->B\nA-->E\nE-->D\nC-->E\nE-->B".as_ptr());
		assert!(!svg.is_null());
		let text = CStr::from_ptr(svg).to_str().unwrap();
		assert!(text.split("<path id=\"edge-").skip(1).any(|s| s
			.split('>')
			.next()
			.unwrap()
			.contains(" C ")));
		diagram_free(svg);
	}
}

// Spread siblings along the outline in geometric order. A cubic has a
// vertical arrival tangent, so the renderer's arrow always faces the target.
fn branch_curves(l: &mut mermaid_rs_renderer::Layout) -> Vec<Option<String>>
{
	use mermaid_rs_renderer::{DiagramKind, NodeShape};
	if l.kind != DiagramKind::Flowchart || !l.subgraphs.is_empty() || l.edges.len() > 300
	{
		return vec![];
	}
	if l.nodes.values().any(|n|
	{
		!matches!(
			n.shape,
			NodeShape::Diamond | NodeShape::Rectangle | NodeShape::RoundRect
		)
	})
	{
		return vec![];
	}
	let original = l.clone();
	// Align a solitary fork with its middle child and carry the alignment
	// upward through a single-column stem.
	let mut rows: Vec<_> = l.nodes.keys().cloned().collect();
	rows.sort_by(|a, b| l.nodes[b].y.total_cmp(&l.nodes[a].y));
	if l.edges
		.iter()
		.all(|e| l.nodes[&e.from].y < l.nodes[&e.to].y)
	{
		for id in rows
		{
			let n = &l.nodes[&id];
			if l.nodes
				.values()
				.any(|p| p.id != id && p.y < n.y + n.height && p.y + p.height > n.y)
			{
				continue;
			}
			let mut xs: Vec<_> = l
				.edges
				.iter()
				.filter(|e| e.from == id)
				.map(|e|
				{
					let p = &l.nodes[&e.to];
					p.x + p.width / 2.
				})
				.collect();
			xs.sort_by(f32::total_cmp);
			if xs.len() % 2 == 1 && l.edges.iter().filter(|e| e.to == id).count() <= 1
			{
				let left = xs[xs.len() / 2] - n.width / 2.;
				if left >= 8. && left + n.width < l.width - 8.
				{
					l.nodes.get_mut(&id).unwrap().x = left;
				}
			}
		}
	}
	let mut paths = vec![None; l.edges.len()];
	let center = |id: &String| l.nodes.get(id).map_or(0., |n| n.x + n.width / 2.);
	for i in 0..l.edges.len()
	{
		let e = &l.edges[i];
		let (Some(a), Some(b)) = (l.nodes.get(&e.from), l.nodes.get(&e.to)) else
		{
			continue;
		};
		if b.y < a.y + a.height + 20. || e.arrow_start || e.from == e.to
		{
			continue;
		}
		let port = |out: bool|
		{
			let mut group: Vec<_> = l
				.edges
				.iter()
				.enumerate()
				.filter(|(_, p)| if out { p.from == e.from } else { p.to == e.to })
				.collect();
			group.sort_by(|(_, p), (_, q)|
			{
				if !out
				{
					let lane = |id: &String|
					{
						let src = &l.nodes[id];
						if l.nodes
							.values()
							.any(|v| v.y > src.y + src.height && v.y + v.height < b.y)
						{
							if center(id) < center(&e.to)
							{
								l.width
							}
							else
							{
								0.
							}
						}
						else
						{
							center(id)
						}
					};
					return lane(&p.from).total_cmp(&lane(&q.from));
				}
				center(&p.to).total_cmp(&center(&q.to))
			});
			let k = group.iter().position(|(j, _)| *j == i).unwrap() as f32;
			let n = if out { a } else { b };
			let u = (2. * k + 1. - group.len() as f32) / group.len() as f32;
			let dx = u * n.width * if out { 0.36 } else { 0.48 };
			let inset = if n.shape == NodeShape::Diamond
			{
				dx.abs() * n.height / n.width
			}
			else
			{
				0.
			};
			(
				n.x + n.width / 2. + dx,
				if out
				{
					n.y + n.height - inset
				}
				else
				{
					n.y + inset
				},
			)
		};
		let (x, y) = port(true);
		let (mut z, h) = port(false);
		let stop = l
			.nodes
			.values()
			.filter(|v| v.y > a.y + a.height && v.y + v.height < b.y)
			.map(|v| v.y + v.height * 0.35)
			.fold(h, f32::min);
		if stop < h && b.shape != NodeShape::Diamond
		{
			for n in l
				.nodes
				.values()
				.filter(|n| n.y + n.height > stop && n.y < h)
			{
				if z >= n.x - 10. && z <= n.x + n.width + 10.
				{
					let lane = if x < n.x
					{
						n.x - 22.
					}
					else
					{
						n.x + n.width + 22.
					};
					if lane > b.x + 8. && lane < b.x + b.width - 8.
					{
						z = lane;
					}
				}
			}
		}
		let dy = stop - y;
		let dx = z - x;
		// For long edges try wider lanes around intermediate nodes.
		for spread in [0.45, 0.85, 1.15, 1.45, 1.8, 2.1]
		{
			let cx = x + spread * dx;
			let cy = y + dy * 0.22;
			let fy = stop - dy * 0.55;
			let at = |t: f32|
			{
				let q = 1. - t;
				(
					q * q * q * x + 3. * q * q * t * cx + (3. * q * t * t + t * t * t) * z,
					q * q * q * y + 3. * q * q * t * cy + 3. * q * t * t * fy + t * t * t * stop,
				)
			};
			if (1..80).any(|k|
			{
				let (px, py) = at(k as f32 / 80.);
				px < 5.
					|| px > l.width - 5.
					|| l.nodes.values().any(|n|
					{
						if n.id == a.id || n.id == b.id
						{
							return false;
						}
						let u = (px - n.x - n.width / 2.).abs() / (n.width / 2. + 9.);
						let v = (py - n.y - n.height / 2.).abs() / (n.height / 2. + 9.);
						if n.shape == NodeShape::Diamond
						{
							u + v < 1.
						}
						else
						{
							u < 1. && v < 1.
						}
					})
			})
			{
				continue;
			}
			if stop < h
				&& l.nodes.values().any(|n|
				{
					n.id != b.id
						&& n.y < h
						&& n.y + n.height > stop
						&& z > n.x - 6.
						&& z < n.x + n.width + 6.
				})
			{
				continue;
			}
			let mut path =
				format!("M {x:.2},{y:.2} C {cx:.2},{cy:.2} {z:.2},{fy:.2} {z:.2},{stop:.2}");
			if stop < h
			{
				path.push_str(&format!(" L {z:.2},{h:.2}"));
			}
			paths[i] = Some(path);
			let edge = &mut l.edges[i];
			edge.points = vec![(x, y), (cx, cy), (z, fy), (z, h)];
			if let Some(label) = &edge.label
			{
				let (px, py) = at(0.56);
				let side = if dx < 0. { -1. } else { 1. };
				let off = label.width / 2. + 10.;
				let lx = if px + side * off > l.width - label.width / 2.
					|| px + side * off < label.width / 2.
				{
					px - side * off
				}
				else
				{
					px + side * off
				};
				edge.label_anchor = Some((lx, py));
			}
			break;
		}
	}
	// A fallback route refers to the original node positions.
	if paths.iter().any(Option::is_none)
		&& l.nodes.iter().any(|(id, n)| n.x != original.nodes[id].x)
	{
		*l = original;
		return vec![];
	}
	paths
}

#[test]
fn split_and_merge_ports()
{
	let source=c"graph TB\nA-->B{Decision}\nB-->|one|C{Left}\nB-->|two|D{Right}\nB-->|three|H[Save]\nC-->E{Nested}\nC-->F[Absolute]\nE-->G[Relative]\nE-->F\nD-->H\nD-->I[Link]\nH-->J[Name]";
	unsafe
	{
		let p = diagram_render(source.as_ptr());
		assert!(!p.is_null());
		let svg = CStr::from_ptr(p).to_str().unwrap();
		let edges: Vec<_> = svg
			.split("<path id=\"edge-")
			.skip(1)
			.map(|s| s.split(" d=\"").nth(1).unwrap().split('"').next().unwrap())
			.collect();
		assert_eq!(edges.len(), 11);
		assert_ne!(edges[1].split(" C ").next(), edges[2].split(" C ").next());
		assert_ne!(
			edges[3].split_whitespace().last(),
			edges[8].split_whitespace().last()
		);
		diagram_free(p);
	}
}
