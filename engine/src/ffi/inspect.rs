//! What a cursor is in, for the preview's cards, as JSON: calls with their arguments and the
//! parameters Typst's functions take, references, labels and generating code.

use std::cell::RefCell;
use std::ffi::{CString, c_char};
use std::ops::Range;

use serde_json::{Value, json};
use typst::syntax::{Lines, Source};

use super::{c_string, catch, text_arg};
use crate::calls::{self, Arg, Call};
use crate::error::{Error, Result};
use crate::format::Mode;
use crate::inspect::{self, Generated, Inspection, Labelled, Reference};
use crate::link::{self, Link};
use crate::params::{self, Param};

thread_local! {
    /// The last text inspected: the next one is parsed again only where it changed.
    static SOURCE: RefCell<Option<Source>> = const { RefCell::new(None) };
}

/// Runs `f` on a text parsed, reusing the last parse where the text is the same.
fn with_source<T>(text: &str, f: impl FnOnce(&Source) -> T) -> T {
    SOURCE.with_borrow_mut(|cached| {
        match cached {
            Some(source) if source.text() != text => {
                source.replace(text);
            }
            Some(_) => {}
            None => *cached = Some(Source::detached(text)),
        }
        f(cached.as_ref().expect("parsed above"))
    })
}

/// UTF-16 positions for byte ones.
struct Utf16<'a>(&'a Lines<String>);

impl Utf16<'_> {
    fn at(&self, byte: usize) -> Result<usize> {
        self.0
            .byte_to_utf16(byte)
            .ok_or_else(|| Error::argument("position outside the text"))
    }
    fn range(&self, range: &Range<usize>) -> Result<Value> {
        Ok(json!({"start": self.at(range.start)?, "end": self.at(range.end)?}))
    }
    fn maybe(&self, range: Option<&Range<usize>>) -> Result<Value> {
        range.map_or(Ok(Value::Null), |r| self.range(r))
    }
}

fn arg_json(arg: &Arg, u: &Utf16) -> Result<Value> {
    Ok(json!({
        "name": arg.name,
        "range": u.range(&arg.range)?,
        "value": u.range(&arg.value)?,
        "kind": arg.kind,
        "call": arg.call.as_ref().map(|c| call_json(c, u, false)).transpose()?,
    }))
}

/// A call; with `described`, also the parameters of the function it calls.
fn call_json(call: &Call, u: &Utf16, described: bool) -> Result<Value> {
    let items = call
        .items
        .iter()
        .map(|a| arg_json(a, u))
        .collect::<Result<Vec<_>>>()?;
    let params = described
        .then(|| params::params(&call.name))
        .flatten()
        .map(|all| all.iter().map(param_json).collect::<Vec<_>>());
    Ok(json!({
        "name": call.name,
        "range": u.range(&call.range)?,
        "callee": u.range(&call.callee)?,
        "parens": u.maybe(call.parens.as_ref())?,
        "args": u.range(&call.args)?,
        "items": items,
        "set": call.set,
        "params": params,
    }))
}

fn param_json(p: &Param) -> Value {
    json!({
        "name": p.name, "docs": p.docs, "positional": p.positional, "named": p.named,
        "required": p.required, "variadic": p.variadic, "settable": p.settable,
        "default": p.default, "types": p.types, "options": p.options,
    })
}

fn reference_json(r: &Reference, u: &Utf16) -> Result<Value> {
    Ok(json!({
        "range": u.range(&r.range)?, "name": r.name, "nameRange": u.range(&r.name_range)?,
        "supplement": u.maybe(r.supplement.as_ref())?, "form": r.form,
    }))
}

fn labelled_json(l: &Labelled, u: &Utf16) -> Result<Value> {
    let label = match &l.label {
        Some((range, name)) => json!({"range": u.range(range)?, "name": name}),
        None => Value::Null,
    };
    Ok(
        json!({"kind": l.kind, "range": u.range(&l.range)?, "label": label, "insert": u.at(l.insert)?}),
    )
}

fn generated_json(g: &Generated, u: &Utf16) -> Result<Value> {
    Ok(json!({"kind": g.kind, "range": u.range(&g.range)?, "name": g.name}))
}

fn mode_name(mode: Mode) -> &'static str {
    match mode {
        Mode::Markup => "markup",
        Mode::Math => "math",
        Mode::Code => "code",
        Mode::Raw => "raw",
    }
}

/// The JSON of an inspection, in UTF-16 positions.
pub fn inspection_json(found: &Inspection, lines: &Lines<String>) -> Result<Value> {
    let u = Utf16(lines);
    let calls = found
        .calls
        .iter()
        .map(|c| call_json(c, &u, true))
        .collect::<Result<Vec<_>>>()?;
    Ok(json!({
        "leaf": found.leaf,
        "mode": mode_name(found.mode),
        "calls": calls,
        "reference": found.reference.as_ref().map(|r| reference_json(r, &u)).transpose()?,
        "labelled": found.labelled.as_ref().map(|l| labelled_json(l, &u)).transpose()?,
        "generated": found.generated.as_ref().map(|g| generated_json(g, &u)).transpose()?,
    }))
}

/// Calls as JSON, with their functions' parameters.
fn calls_json(found: &[Call], lines: &Lines<String>) -> Result<Value> {
    let u = Utf16(lines);
    Ok(Value::Array(
        found
            .iter()
            .map(|c| call_json(c, &u, true))
            .collect::<Result<_>>()?,
    ))
}

/// A link as JSON, in UTF-16 positions: a link without text has its body at the target's end.
pub fn link_json(found: &Link, lines: &Lines<String>) -> Result<Value> {
    let u = Utf16(lines);
    let body = found
        .body
        .clone()
        .unwrap_or(found.target.end..found.target.end);
    Ok(json!({
        "start": u.at(found.range.start)?, "end": u.at(found.range.end)?,
        "targetStart": u.at(found.target.start)?, "targetEnd": u.at(found.target.end)?,
        "bodyStart": u.at(body.start)?, "bodyEnd": u.at(body.end)?,
        "hasBody": found.body.is_some(),
    }))
}

/// Hands JSON over as a C string, or NULL.
fn into_c(json: Result<Value>) -> *mut c_char {
    match json {
        Ok(value) => c_string(&value.to_string()).into_raw(),
        Err(_) => std::ptr::null_mut(),
    }
}

/// # Safety
/// `utf8` is null (with len 0) or points to len readable bytes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_inspect(
    utf8: *const c_char,
    len: usize,
    position: usize,
) -> *mut c_char {
    into_c(catch(|| {
        // SAFETY: passed on from the caller.
        let text = unsafe { text_arg(utf8, len) }?;
        with_source(text, |source| {
            let byte = source
                .lines()
                .utf16_to_byte(position)
                .ok_or_else(|| Error::argument("position outside the text"))?;
            inspection_json(&inspect::inspect(source, byte), source.lines())
        })
    }))
}

/// # Safety
/// `utf8` is null (with len 0) or points to len readable bytes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_inspect_spacers(utf8: *const c_char, len: usize) -> *mut c_char {
    into_c(catch(|| {
        // SAFETY: passed on from the caller.
        let text = unsafe { text_arg(utf8, len) }?;
        with_source(text, |source| {
            calls_json(&calls::spacers(source), source.lines())
        })
    }))
}

/// # Safety
/// `utf8` is null (with len 0) or points to len readable bytes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_inspect_set_rules(utf8: *const c_char, len: usize) -> *mut c_char {
    into_c(catch(|| {
        // SAFETY: passed on from the caller.
        let text = unsafe { text_arg(utf8, len) }?;
        with_source(text, |source| {
            calls_json(&calls::set_rules(source), source.lines())
        })
    }))
}

/// # Safety
/// `utf8` is null (with len 0) or points to len readable bytes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_inspect_link(
    utf8: *const c_char,
    len: usize,
    position: usize,
) -> *mut c_char {
    into_c(catch(|| {
        // SAFETY: passed on from the caller.
        let text = unsafe { text_arg(utf8, len) }?;
        with_source(text, |source| {
            let byte = source
                .lines()
                .utf16_to_byte(position)
                .ok_or_else(|| Error::argument("position outside the text"))?;
            match link::link_at(source, byte) {
                Some(found) => link_json(&found, source.lines()),
                None => Ok(Value::Null),
            }
        })
    }))
}

/// # Safety
/// `text` is null or came from a pt_inspect function and was not freed yet.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_string_free(text: *mut c_char) {
    if !text.is_null() {
        // SAFETY: the caller promises it came from `CString::into_raw`.
        drop(unsafe { CString::from_raw(text) });
    }
}
