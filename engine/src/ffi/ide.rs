//! Completions and highlighting.

use std::ffi::{CString, c_char, c_int};

use typst::syntax::Tag;

use super::{PtResult, PtWorld, c_string, catch, free, into_raw, path_arg, query, text_arg};
use crate::highlight::{self, Highlight};
use crate::ide::{self, Completion, Kind};

/// A completion with its strings ready for C.
struct CCompletion {
    label: CString,
    apply: CString,
    detail: CString,
    kind: Kind,
}

impl From<Completion> for CCompletion {
    fn from(completion: Completion) -> Self {
        Self {
            label: c_string(&completion.label),
            apply: c_string(&completion.apply),
            detail: c_string(&completion.detail),
            kind: completion.kind,
        }
    }
}

/// PtCompletions.
pub struct PtCompletions {
    from: usize,
    items: Vec<CCompletion>,
}

/// PtHighlights.
pub struct PtHighlights(Vec<Highlight>);

/// # Safety
/// Pointers are null or valid, as in peertype_typst.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_world_complete(
    world: *mut PtWorld,
    result: *const PtResult,
    path: *const c_char,
    position: usize,
    explicit_request: c_int,
) -> *mut PtCompletions {
    // SAFETY: passed on from the caller.
    into_raw(unsafe {
        PtWorld::with(world, |world| {
            let document = result.as_ref().and_then(|result| result.document.as_ref());
            let id = path_arg(path)?;
            let found = ide::complete(
                &world.project,
                document,
                id,
                position,
                explicit_request != 0,
            )?;
            Ok(found.map(|(from, items)| PtCompletions {
                from,
                items: items.into_iter().map(CCompletion::from).collect(),
            }))
        })
    })
}

/// # Safety
/// `completions` is null or live, not used afterwards.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_completions_free(completions: *mut PtCompletions) {
    // SAFETY: passed on from the caller.
    unsafe { free(completions) }
}

/// # Safety
/// `completions` is null or live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_completions_from(completions: *const PtCompletions) -> usize {
    // SAFETY: passed on from the caller.
    unsafe { query(completions, 0, |completions| Some(completions.from)) }
}

/// # Safety
/// `completions` is null or live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_completions_count(completions: *const PtCompletions) -> usize {
    // SAFETY: passed on from the caller.
    unsafe { query(completions, 0, |completions| Some(completions.items.len())) }
}

/// Reads a field of a completion.
///
/// # Safety
/// `completions` is null or live.
unsafe fn item<R>(
    completions: *const PtCompletions,
    index: usize,
    default: R,
    f: impl FnOnce(&CCompletion) -> R,
) -> R {
    // SAFETY: passed on from the caller.
    unsafe {
        query(completions, default, |completions| {
            completions.items.get(index).map(f)
        })
    }
}

/// # Safety
/// `completions` is null or live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_completions_label(
    completions: *const PtCompletions,
    index: usize,
) -> *const c_char {
    // SAFETY: passed on from the caller.
    unsafe { item(completions, index, c"".as_ptr(), |item| item.label.as_ptr()) }
}

/// # Safety
/// `completions` is null or live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_completions_apply(
    completions: *const PtCompletions,
    index: usize,
) -> *const c_char {
    // SAFETY: passed on from the caller.
    unsafe { item(completions, index, c"".as_ptr(), |item| item.apply.as_ptr()) }
}

/// # Safety
/// `completions` is null or live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_completions_detail(
    completions: *const PtCompletions,
    index: usize,
) -> *const c_char {
    // SAFETY: passed on from the caller.
    unsafe {
        item(completions, index, c"".as_ptr(), |item| {
            item.detail.as_ptr()
        })
    }
}

/// # Safety
/// `completions` is null or live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_completions_kind(
    completions: *const PtCompletions,
    index: usize,
) -> c_int {
    // SAFETY: passed on from the caller; Kind's order is PT_COMPLETION_*'s.
    unsafe { item(completions, index, 0, |item| item.kind as c_int) }
}

/// # Safety
/// `utf8` is null (with len 0) or points to len readable bytes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_highlight(utf8: *const c_char, len: usize) -> *mut PtHighlights {
    into_raw(catch(|| {
        // SAFETY: passed on from the caller.
        let text = unsafe { text_arg(utf8, len) }?;
        Ok(Some(PtHighlights(highlight::highlights(text))))
    }))
}

/// # Safety
/// `highlights` is null or live, not used afterwards.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_highlights_free(highlights: *mut PtHighlights) {
    // SAFETY: passed on from the caller.
    unsafe { free(highlights) }
}

/// # Safety
/// `highlights` is null or live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_highlights_count(highlights: *const PtHighlights) -> usize {
    // SAFETY: passed on from the caller.
    unsafe { query(highlights, 0, |highlights| Some(highlights.0.len())) }
}

/// # Safety
/// `highlights` is null or live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_highlights_start(
    highlights: *const PtHighlights,
    index: usize,
) -> usize {
    // SAFETY: passed on from the caller.
    unsafe {
        query(highlights, 0, |highlights| {
            Some(highlights.0.get(index)?.start)
        })
    }
}

/// # Safety
/// `highlights` is null or live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_highlights_end(highlights: *const PtHighlights, index: usize) -> usize {
    // SAFETY: passed on from the caller.
    unsafe {
        query(highlights, 0, |highlights| {
            Some(highlights.0.get(index)?.end)
        })
    }
}

/// # Safety
/// `highlights` is null or live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_highlights_tag(highlights: *const PtHighlights, index: usize) -> c_int {
    // SAFETY: passed on from the caller.
    unsafe {
        query(highlights, 0, |highlights| {
            tag_code(highlights.0.get(index)?.tag)
        })
    }
}

/// PT_TAG_*: the tag's place in typst_syntax::Tag's order.
fn tag_code(tag: Tag) -> Option<c_int> {
    Tag::LIST
        .iter()
        .position(|&listed| listed == tag)
        .and_then(|i| c_int::try_from(i).ok())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn tag_codes_follow_the_header() {
        assert_eq!(Tag::LIST.len(), 22, "PT_TAG_* lists 22 tags");
        assert_eq!(tag_code(Tag::Comment), Some(0));
        assert_eq!(tag_code(Tag::Heading), Some(9));
        assert_eq!(tag_code(Tag::MathGroupingParens), Some(14));
        assert_eq!(tag_code(Tag::Error), Some(21));
    }

    #[test]
    fn completion_kinds_follow_the_header() {
        assert_eq!(Kind::Syntax as c_int, 0);
        assert_eq!(Kind::Font as c_int, 8);
        assert_eq!(Kind::Symbol as c_int, 9);
    }
}
