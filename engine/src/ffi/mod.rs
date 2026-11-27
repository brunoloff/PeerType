//! The C interface of engine/include/peertype_typst.h.
//!
//! Every function catches panics (they become PT_ERR_PANIC or NULL) and checks its arguments
//! (null pointers, UTF-8, paths) before handing over to the safe modules.

mod format;
mod ide;
mod image;
mod inspect;
mod places;
mod result;
mod world;

use std::any::Any;
use std::ffi::{CStr, CString, c_char, c_int};
use std::panic::{self, AssertUnwindSafe};

use typst::syntax::FileId;

use crate::error::{Error, Result};
use crate::paths;

// Everything public in the submodules is the C interface: its types and extern functions.
pub use self::format::*;
pub use self::ide::*;
pub use self::image::*;
pub use self::inspect::*;
pub use self::places::*;
pub use self::result::*;
pub use self::world::*;

/// PT_OK.
const OK: c_int = 0;

/// Runs `f`, turning a panic into `Error::Panic`.
fn catch<T>(f: impl FnOnce() -> Result<T>) -> Result<T> {
    panic::catch_unwind(AssertUnwindSafe(f))
        .unwrap_or_else(|payload| Err(Error::Panic(panic_message(&*payload))))
}

fn panic_message(payload: &(dyn Any + Send)) -> String {
    if let Some(message) = payload.downcast_ref::<&str>() {
        message.to_string()
    } else if let Some(message) = payload.downcast_ref::<String>() {
        message.clone()
    } else {
        "unknown panic".to_string()
    }
}

/// Reads an object the app passed, or for a null pointer the default; panics give the default
/// too (these accessors have no way to report errors).
///
/// # Safety
/// `object` is null or points to a live `T`.
unsafe fn query<T, R>(object: *const T, default: R, f: impl FnOnce(&T) -> Option<R>) -> R {
    // SAFETY: the caller promises the pointer is null or valid.
    let Some(object) = (unsafe { object.as_ref() }) else {
        return default;
    };
    catch(|| Ok(f(object))).ok().flatten().unwrap_or(default)
}

/// The C code for a result.
fn status(result: Result<()>) -> c_int {
    match result {
        Ok(()) => OK,
        Err(err) => err.code(),
    }
}

/// Hands an object over to the app, or NULL.
fn into_raw<T>(result: Result<Option<T>>) -> *mut T {
    match result {
        Ok(Some(object)) => Box::into_raw(Box::new(object)),
        Ok(None) | Err(_) => std::ptr::null_mut(),
    }
}

/// Frees an object handed over with `into_raw`.
///
/// # Safety
/// `object` is null or came from `into_raw` and was not freed yet.
unsafe fn free<T>(object: *mut T) {
    if !object.is_null() {
        // SAFETY: the caller promises it came from `Box::into_raw` and is not freed yet.
        let object = unsafe { Box::from_raw(object) };
        // The free functions return nothing, so a panic while dropping cannot be reported;
        // it only must not unwind into C.
        let _ = catch(|| {
            drop(object);
            Ok(())
        });
    }
}

/// A C string of a Rust one; NUL bytes, which C strings cannot hold, are dropped.
fn c_string(text: &str) -> CString {
    CString::new(text.replace('\0', "")).expect("NUL bytes were removed")
}

/// Reads a NUL-terminated UTF-8 string argument.
///
/// # Safety
/// `text` is null or a NUL-terminated string.
unsafe fn str_arg<'a>(text: *const c_char, what: &str) -> Result<&'a str> {
    if text.is_null() {
        return Err(Error::argument(format!("{what} is null")));
    }
    // SAFETY: the caller promises a NUL-terminated string.
    unsafe { CStr::from_ptr(text) }
        .to_str()
        .map_err(|_| Error::argument(format!("{what} is not UTF-8")))
}

/// Reads a project path argument.
///
/// # Safety
/// `path` is null or a NUL-terminated string.
unsafe fn path_arg(path: *const c_char) -> Result<FileId> {
    // SAFETY: passed on from the caller.
    paths::project_file(unsafe { str_arg(path, "path") }?)
}

/// Reads a byte buffer argument; null is accepted for an empty one.
///
/// # Safety
/// `data` is null or points to `len` readable bytes.
unsafe fn bytes_arg<'a>(data: *const u8, len: usize) -> Result<&'a [u8]> {
    if data.is_null() {
        return if len == 0 {
            Ok(&[])
        } else {
            Err(Error::argument("data is null"))
        };
    }
    // SAFETY: the caller promises `len` readable bytes.
    Ok(unsafe { std::slice::from_raw_parts(data, len) })
}

/// Reads a UTF-8 text argument with an explicit length.
///
/// # Safety
/// `text` is null or points to `len` readable bytes.
unsafe fn text_arg<'a>(text: *const c_char, len: usize) -> Result<&'a str> {
    // SAFETY: passed on from the caller.
    let bytes = unsafe { bytes_arg(text.cast(), len) }?;
    std::str::from_utf8(bytes).map_err(|_| Error::argument("text is not UTF-8"))
}

/// Writes through an out pointer the app passed.
///
/// # Safety
/// `out` is null or valid for writes.
unsafe fn write_out<T>(out: *mut T, value: T, what: &str) -> Result<()> {
    if out.is_null() {
        return Err(Error::argument(format!("{what} is null")));
    }
    // SAFETY: the caller promises the pointer is valid for writes.
    unsafe { out.write(value) };
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn panics_become_panic_errors_with_their_message() {
        let result: Result<()> = catch(|| panic!("boom {}", 42));
        assert_eq!(result, Err(Error::Panic("boom 42".to_string())));
        assert_eq!(catch(|| Ok(7)), Ok(7));
    }

    #[test]
    fn c_strings_drop_nul_bytes() {
        assert_eq!(c_string("a\0b").as_bytes(), b"ab");
    }
}
