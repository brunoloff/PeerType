//! PeerType's Typst engine: a project's files held in memory, compiled incrementally with
//! Typst, behind the C interface of include/peertype_typst.h (see the `ffi` module).

pub mod calls;
pub mod caret;
pub mod compile;
pub mod equation;
pub mod error;
pub mod ffi;
pub mod files;
pub mod format;
pub mod format_blocks;
pub mod format_inline;
pub mod glyphs;
pub mod highlight;
pub mod hit;
pub mod ide;
pub mod inspect;
pub mod label_place;
pub mod line_caret;
pub mod link;
pub mod math_caret;
pub mod packages;
pub mod params;
pub mod paths;
pub mod pending_caret;
pub mod relayout;
pub mod render;
pub mod selection;
pub mod span_pages;
pub mod world;
