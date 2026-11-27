//! The engine's errors, each matching one of the C interface's PT_ERR_* codes.

use std::fmt::{self, Display, Formatter};

/// Why a call failed.
#[derive(Debug, Clone, PartialEq, Eq)]
pub enum Error {
    /// A null pointer, invalid UTF-8, a bad path or an out-of-range position.
    Argument(String),
    /// No such file in the world (or no document to work on).
    NotFound(String),
    /// Typst (or the engine) panicked.
    Panic(String),
}

impl Error {
    pub fn argument(message: impl Into<String>) -> Self {
        Self::Argument(message.into())
    }

    pub fn not_found(message: impl Into<String>) -> Self {
        Self::NotFound(message.into())
    }

    /// The PT_ERR_* code.
    pub fn code(&self) -> i32 {
        match self {
            Self::Argument(_) => 1,
            Self::NotFound(_) => 2,
            Self::Panic(_) => 3,
        }
    }
}

impl Display for Error {
    fn fmt(&self, f: &mut Formatter) -> fmt::Result {
        match self {
            Self::Argument(message) => write!(f, "invalid argument: {message}"),
            Self::NotFound(message) => write!(f, "not found: {message}"),
            Self::Panic(message) => write!(f, "Typst panicked: {message}"),
        }
    }
}

impl std::error::Error for Error {}

pub type Result<T> = std::result::Result<T, Error>;
