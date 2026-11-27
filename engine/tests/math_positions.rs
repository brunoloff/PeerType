//! Carets inside complex equations (CU-11), and the equation around a cursor (ML-01, ML-05).

mod common;

use common::{Doc, at, boundaries_in, compile_main};
use peertype_typst::caret::Caret;
use peertype_typst::equation::equation_at;

const MATH: &str = "Inline $a/b + sum_(k=1)^n k$ math, $x_1^2 + \"text\"$ too.
$ lim_(x -> 0) (sin x)/x = mat(1, 2; 3, 4) $
$ integral_0^infinity e^(-x^2) dif x = sqrt(pi)/2 $
$ sum_(i=1)^n i = (n(n+1))/2 + vec(a, b) dot.op c $
Done.
";

/// The equations of MATH: their text and whether they are display math.
const EQUATIONS: &[(&str, bool)] = &[
    ("$a/b + sum_(k=1)^n k$", false),
    ("$x_1^2 + \"text\"$", false),
    ("$ lim_(x -> 0) (sin x)/x = mat(1, 2; 3, 4) $", true),
    ("$ integral_0^infinity e^(-x^2) dif x = sqrt(pi)/2 $", true),
    ("$ sum_(i=1)^n i = (n(n+1))/2 + vec(a, b) dot.op c $", true),
];

fn carets_of(doc: &Doc, equation: &str) -> Vec<(usize, Vec<Caret>)> {
    let start = at(MATH, equation);
    boundaries_in(MATH, &(start..start + equation.len()))
        .into_iter()
        .map(|cursor| (cursor, doc.carets("main.typ", cursor)))
        .collect()
}

#[test]
fn every_place_in_an_equation_has_one_exact_caret() {
    let doc = compile_main(MATH);
    let width = doc.document.pages()[0].frame.width().to_pt();
    for (equation, _) in EQUATIONS {
        for (cursor, found) in carets_of(&doc, equation) {
            assert_eq!(found.len(), 1, "{equation} @{cursor}: {found:?}");
            let caret = found[0];
            assert!(caret.exact, "{equation} @{cursor}: {caret:?}");
            assert!(
                caret.x > 0.0 && caret.x < width,
                "{equation} @{cursor}: {caret:?}"
            );
            assert!(caret.height > 3.0 && caret.height < 60.0, "{caret:?}");
        }
    }
}

#[test]
fn the_edges_of_an_equation_are_its_leftmost_and_rightmost_carets() {
    let doc = compile_main(MATH);
    for (equation, _) in EQUATIONS {
        let all = carets_of(&doc, equation);
        let xs: Vec<f64> = all.iter().map(|(_, c)| c[0].x).collect();
        let (first, last) = (xs[0], xs[xs.len() - 1]);
        assert!(xs.iter().all(|&x| x >= first - 0.01), "{equation}: {xs:?}");
        assert!(xs.iter().all(|&x| x <= last + 0.01), "{equation}: {xs:?}");
        // Just outside the dollars, the caret stands at the same edges.
        let start = at(MATH, equation);
        let outside = doc.one("main.typ", start + equation.len());
        assert!((outside.x - last).abs() < 0.01, "{equation}: {outside:?}");
    }
}

/// (place, place): the first caret is above the second (a smaller top, not overlapping).
const ABOVE: &[(&str, &str)] = &[
    ("a/b", "b + sum"),  // numerator over denominator
    ("n k$", "k=1"),     // upper limit over lower limit
    ("1, 2;", "3, 4)"),  // matrix rows
    ("x)/x", "x = mat"), // fraction with a function in it
    ("infinity", "0^"),  // integral limits
    ("pi)/2", "2 $"),    // numerator under a root over denominator
    ("a, b)", "b) dot"), // vector entries
];

fn place(doc: &Doc, needle: &str) -> Caret {
    doc.one("main.typ", at(MATH, needle))
}

#[test]
fn stacked_parts_have_carets_one_above_the_other() {
    let doc = compile_main(MATH);
    for (upper, lower) in ABOVE {
        let (high, low) = (place(&doc, upper), place(&doc, lower));
        assert!(
            high.top + high.height / 2.0 < low.top,
            "{upper} over {lower}: {high:?} {low:?}"
        );
    }
}

/// (place, place): the first caret is left of the second on the same row.
const LEFT_OF: &[(&str, &str)] = &[
    ("1, 2;", "2; 3"),
    ("3, 4", "4)"),
    ("e^", "-x^2"),
    ("dif x", "x = sqrt"),
    ("i = (", "n(n+1)"),
];

#[test]
fn parts_of_a_row_have_carets_left_to_right() {
    let doc = compile_main(MATH);
    for (left, right) in LEFT_OF {
        let (a, b) = (place(&doc, left), place(&doc, right));
        assert!(a.x < b.x, "{left} before {right}: {a:?} {b:?}");
    }
}

#[test]
fn big_operators_have_tall_carets() {
    let doc = compile_main(MATH);
    for (operator, small) in [("sum_(i", "i = ("), ("integral", "dif x")] {
        let (big, normal) = (place(&doc, operator), place(&doc, small));
        assert!(
            big.height > normal.height * 1.2,
            "{operator}: {big:?} {normal:?}"
        );
    }
}

#[test]
fn every_place_knows_the_equation_around_it() {
    let source = typst::syntax::Source::detached(MATH);
    for (equation, block) in EQUATIONS {
        let start = at(MATH, equation);
        let end = start + equation.len();
        for cursor in boundaries_in(MATH, &(start..end)) {
            let found = equation_at(&source, cursor);
            if cursor == start || cursor == end {
                assert!(found.is_none(), "{equation} @{cursor}: outside the dollars");
                continue;
            }
            let found = found.unwrap_or_else(|| panic!("{equation} @{cursor}"));
            assert_eq!(found.range, start..end, "{equation} @{cursor}");
            assert_eq!(found.block, *block, "{equation}");
        }
    }
    assert!(equation_at(&source, at(MATH, "Done")).is_none());
    assert!(equation_at(&source, MATH.len()).is_none());
}
