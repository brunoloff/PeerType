//! Compiling again after an edit, starting from where things were.
//!
//! Typst lays a document out until what it asks about itself (where labels are, page numbers,
//! counters) stops changing, starting each compile from knowing nothing: after an edit, the
//! first pass lays out every reference unresolved, a second resolves them, a third confirms.
//! Started instead from the last compile's answers, which an edit rarely changes, one pass
//! usually confirms them. The loop is Typst's own (`typst::compile`), but for where it starts.

use std::collections::HashSet;
use std::sync::Arc;

use typst::World;
use typst::comemo::{Constraint, Track, Tracked};
use typst::diag::{SourceDiagnostic, SourceResult, Warned};
use typst::ecow::EcoVec;
use typst::engine::{Engine, Route, Sink, Traced};
use typst::foundations::{Content, Output, StyleChain, TargetElem};
use typst::introspection::{Introspector, MAX_ITERS};
use typst::utils::{Protected, hash128};
use typst_layout::{PagedDocument, PagedIntrospector};

/// Compiles `world`'s main file, laying out first with `seed` (the last compile's answers).
/// None when the layout did not settle within Typst's limit of passes: Typst's own compile then
/// gives its result, with its warnings about what kept changing.
pub fn compile_from(
    world: &dyn World,
    seed: Arc<PagedIntrospector>,
) -> Option<Warned<SourceResult<PagedDocument>>> {
    let mut sink = Sink::new();
    let output = match settle(world, seed, &mut sink) {
        Some(Ok(document)) => {
            let delayed = sink.delayed();
            if delayed.is_empty() {
                Ok(document)
            } else {
                Err(delayed)
            }
        }
        Some(Err(errors)) => Err(errors),
        None => return None,
    };
    Some(Warned {
        output: output.map_err(deduplicate),
        warnings: sink.warnings(),
    })
}

/// Each error once, as Typst's own compile reports them.
fn deduplicate(mut errors: EcoVec<SourceDiagnostic>) -> EcoVec<SourceDiagnostic> {
    let mut seen = HashSet::new();
    errors.retain(|error| seen.insert(hash128(&(&error.span, &error.message))));
    errors
}

/// Evaluates the main file and lays it out until it settles; None if it does not.
fn settle(
    world: &dyn World,
    mut known: Arc<PagedIntrospector>,
    sink: &mut Sink,
) -> Option<SourceResult<PagedDocument>> {
    let world = world.track();
    let traced = Traced::default();
    let content = match evaluate(world, traced.track(), sink)? {
        Ok(content) => content,
        Err(errors) => return Some(Err(errors)),
    };
    let library = world.library();
    let target = TargetElem::target.set(PagedDocument::target()).wrap();
    let styles = StyleChain::new(&library.styles);
    let styles = styles.chain(&target);
    for _ in 0..MAX_ITERS {
        let constraint = Constraint::new();
        let mut subsink = Sink::new();
        let mut engine = Engine {
            library,
            world,
            introspector: Protected::new(
                (known.as_ref() as &dyn Introspector).track_with(&constraint),
            ),
            traced: traced.track(),
            sink: subsink.track_mut(),
            route: Route::default(),
        };
        let document = match PagedDocument::create(&mut engine, &content, styles) {
            Ok(document) => document,
            Err(errors) => return Some(Err(errors)),
        };
        if constraint.validate(document.introspector().as_ref() as &dyn Introspector) {
            sink.extend_from_sink(subsink);
            return Some(Ok(document));
        }
        known = document.introspector().clone();
    }
    None
}

/// The main file evaluated into content; None when it cannot be read (Typst's own compile
/// then says why).
fn evaluate(
    world: Tracked<dyn World + '_>,
    traced: Tracked<Traced>,
    sink: &mut Sink,
) -> Option<SourceResult<Content>> {
    let main = world.source(world.main()).ok()?;
    let module = typst_eval::eval(
        world,
        world.library(),
        traced,
        sink.track_mut(),
        Route::default().track(),
        &main,
    );
    Some(module.map(|module| module.content()))
}
