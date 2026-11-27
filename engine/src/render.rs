//! Rasterizing pages, and telling whether a page changed.

use typst::utils::{Scalar, hash128};
use typst_layout::Page;
use typst_render::RenderOptions;

use crate::error::{Error, Result};

/// A rasterized page: premultiplied RGBA, rows top to bottom.
pub struct Image {
    pub width: u32,
    pub height: u32,
    pub data: Vec<u8>,
}

/// Rasterizes a page at the given pixels per point, onto white.
pub fn render(page: &Page, pixels_per_point: f32) -> Result<Image> {
    if !pixels_per_point.is_finite() || pixels_per_point <= 0.0 {
        return Err(Error::argument(format!(
            "pixels per point {pixels_per_point}"
        )));
    }
    let options = RenderOptions {
        pixel_per_pt: Scalar::new(pixels_per_point.into()),
        render_bleed: false,
    };
    let pixmap = typst_render::render(page, &options);
    let (width, height) = (pixmap.width(), pixmap.height());
    let mut data = pixmap.take();
    // Pages filled with `none` (or a translucent paint) are transparent; the preview shows
    // them on white, like paper.
    composite_onto_white(&mut data);
    Ok(Image {
        width,
        height,
        data,
    })
}

/// Puts premultiplied RGBA pixels over white: each channel gains what alpha lets through.
fn composite_onto_white(data: &mut [u8]) {
    for pixel in data.chunks_exact_mut(4) {
        let through = 255 - pixel[3];
        for channel in &mut pixel[..3] {
            *channel = channel.saturating_add(through);
        }
        pixel[3] = 255;
    }
}

/// A hash of what the page shows: the same for the same contents, across compiles.
pub fn page_hash(page: &Page) -> u64 {
    // Folding keeps both halves of the 128-bit hash in play.
    let hash = hash128(page);
    (hash as u64) ^ ((hash >> 64) as u64)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn transparent_and_translucent_pixels_end_up_on_white() {
        // Transparent, opaque red, half-transparent black (premultiplied).
        let mut data = vec![0, 0, 0, 0, 255, 0, 0, 255, 0, 0, 0, 128];
        composite_onto_white(&mut data);
        assert_eq!(
            data,
            vec![255, 255, 255, 255, 255, 0, 0, 255, 127, 127, 127, 255]
        );
    }
}
