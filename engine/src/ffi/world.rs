//! Worlds and their files.

use std::ffi::{CString, c_char, c_int};
use std::path::PathBuf;

use typst::foundations::Bytes;

use super::{bytes_arg, c_string, catch, free, into_raw, path_arg, status, str_arg, text_arg};
use crate::error::{Error, Result};
use crate::world::{Options, Project};

/// PtWorldOptions.
#[repr(C)]
pub struct PtWorldOptions {
    pub system_fonts: c_int,
    pub package_cache_dir: *const c_char,
    pub allow_downloads: c_int,
}

/// PtWorld: a project and the last error of a call on it.
pub struct PtWorld {
    pub(crate) project: Project,
    last_error: CString,
}

impl PtWorld {
    /// Runs `f` on the world, catching panics and keeping the error for pt_world_last_error.
    ///
    /// # Safety
    /// `world` is null or a live world.
    pub(crate) unsafe fn with<T>(
        world: *mut PtWorld,
        f: impl FnOnce(&mut PtWorld) -> Result<T>,
    ) -> Result<T> {
        // SAFETY: the caller promises the pointer is null or valid.
        let Some(world) = (unsafe { world.as_mut() }) else {
            return Err(Error::argument("world is null"));
        };
        world.last_error = CString::default();
        let result = catch(|| f(world));
        if let Err(err) = &result {
            world.last_error = c_string(&err.to_string());
        }
        result
    }
}

/// # Safety
/// `options` is null or valid, its strings NUL-terminated.
unsafe fn options(options: *const PtWorldOptions) -> Result<Options> {
    // SAFETY: the caller promises the pointer is null or valid.
    let Some(options) = (unsafe { options.as_ref() }) else {
        return Ok(Options::default());
    };
    let package_cache_dir = if options.package_cache_dir.is_null() {
        None
    } else {
        // SAFETY: the caller promises a NUL-terminated string.
        Some(PathBuf::from(unsafe {
            str_arg(options.package_cache_dir, "package_cache_dir")
        }?))
    };
    Ok(Options {
        system_fonts: options.system_fonts != 0,
        package_cache_dir,
        allow_downloads: options.allow_downloads != 0,
    })
}

/// # Safety
/// `options` is null (for the defaults) or valid, as in peertype_typst.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_world_new(options: *const PtWorldOptions) -> *mut PtWorld {
    into_raw(catch(|| {
        // SAFETY: passed on from the caller.
        let options = unsafe { self::options(options) }?;
        Ok(Some(PtWorld {
            project: Project::new(&options),
            last_error: CString::default(),
        }))
    }))
}

/// # Safety
/// `world` is null or a live world, not used afterwards.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_world_free(world: *mut PtWorld) {
    // SAFETY: passed on from the caller.
    unsafe { free(world) }
}

/// # Safety
/// `world` is null or a live world.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_world_last_error(world: *const PtWorld) -> *const c_char {
    // SAFETY: passed on from the caller.
    unsafe { super::query(world, c"".as_ptr(), |world| Some(world.last_error.as_ptr())) }
}

/// # Safety
/// Pointers are null or valid, as in peertype_typst.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_world_set_main(world: *mut PtWorld, path: *const c_char) -> c_int {
    // SAFETY: passed on from the caller.
    status(unsafe {
        PtWorld::with(world, |world| {
            world.project.set_main(path_arg(path)?);
            Ok(())
        })
    })
}

/// # Safety
/// Pointers are null or valid, as in peertype_typst.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_world_set_text(
    world: *mut PtWorld,
    path: *const c_char,
    utf8: *const c_char,
    len: usize,
) -> c_int {
    // SAFETY: passed on from the caller.
    status(unsafe {
        PtWorld::with(world, |world| {
            let (id, text) = (path_arg(path)?, text_arg(utf8, len)?);
            world.project.files.set_text(id, text);
            Ok(())
        })
    })
}

/// # Safety
/// Pointers are null or valid, as in peertype_typst.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_world_edit(
    world: *mut PtWorld,
    path: *const c_char,
    start: usize,
    end: usize,
    utf8: *const c_char,
    len: usize,
) -> c_int {
    // SAFETY: passed on from the caller.
    status(unsafe {
        PtWorld::with(world, |world| {
            let (id, text) = (path_arg(path)?, text_arg(utf8, len)?);
            world.project.files.edit(id, start, end, text)
        })
    })
}

/// # Safety
/// Pointers are null or valid, as in peertype_typst.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_world_set_bytes(
    world: *mut PtWorld,
    path: *const c_char,
    data: *const u8,
    len: usize,
) -> c_int {
    // SAFETY: passed on from the caller.
    status(unsafe {
        PtWorld::with(world, |world| {
            let (id, data) = (path_arg(path)?, bytes_arg(data, len)?);
            world.project.files.set_bytes(id, Bytes::new(data.to_vec()));
            Ok(())
        })
    })
}

/// # Safety
/// Pointers are null or valid, as in peertype_typst.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_world_remove(world: *mut PtWorld, path: *const c_char) -> c_int {
    // SAFETY: passed on from the caller.
    status(unsafe {
        PtWorld::with(world, |world| {
            let id = path_arg(path)?;
            if world.project.files.remove(id) {
                Ok(())
            } else {
                Err(Error::not_found(crate::paths::display(id)))
            }
        })
    })
}
