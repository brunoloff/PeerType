//! Rendered pages.

use super::{PtResult, catch, free, into_raw, query};
use crate::render::{self, Image};

/// PtImage.
pub struct PtImage(Image);

/// # Safety
/// `result` is null or a live result.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_render_page(
    result: *const PtResult,
    page: usize,
    pixels_per_point: f32,
) -> *mut PtImage {
    // SAFETY: the caller promises the pointer is null or valid.
    let Some(result) = (unsafe { result.as_ref() }) else {
        return std::ptr::null_mut();
    };
    into_raw(catch(|| {
        let Some(page) = result
            .document
            .as_ref()
            .and_then(|doc| doc.pages().get(page))
        else {
            return Ok(None);
        };
        render::render(page, pixels_per_point).map(|image| Some(PtImage(image)))
    }))
}

/// # Safety
/// `image` is null or a live image, not used afterwards.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_image_free(image: *mut PtImage) {
    // SAFETY: passed on from the caller.
    unsafe { free(image) }
}

/// # Safety
/// `image` is null or a live image.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_image_width(image: *const PtImage) -> u32 {
    // SAFETY: passed on from the caller.
    unsafe { query(image, 0, |image| Some(image.0.width)) }
}

/// # Safety
/// `image` is null or a live image.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_image_height(image: *const PtImage) -> u32 {
    // SAFETY: passed on from the caller.
    unsafe { query(image, 0, |image| Some(image.0.height)) }
}

/// # Safety
/// `image` is null or a live image.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_image_data(image: *const PtImage) -> *const u8 {
    // SAFETY: passed on from the caller.
    unsafe { query(image, std::ptr::null(), |image| Some(image.0.data.as_ptr())) }
}
