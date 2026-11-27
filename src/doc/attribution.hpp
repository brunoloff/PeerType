#pragma once

#include "doc/project_doc.hpp"

#include <QString>

#include <cstdint>
#include <vector>

namespace peertype::doc {

// A person, with the Yrs clients (devices and sessions) that wrote for them.
struct Author {
    QString name;
    QString email;
    std::vector<std::uint64_t> clients;
    bool operator==(const Author &) const = default;
};

// One commit of a squash: the texts with the changes of this author and those before them.
struct Stage {
    Author author;
    Texts texts;
};

// Splits what changed since a snapshot into one stage per author (docs/design.md, "Save and
// push"). Authors are those with changes since then, in the order they joined; clients that
// never registered form an author named "Unknown". Authors whose changes leave the texts as
// they were (only metadata, or text someone else deleted again) get no stage. Stage i holds the
// texts with the changes of authors 0..i only: an item is visible if it was visible at `since`, or
// was inserted since by one of them, and none of them deleted it. The last stage is always exactly
// the document's texts: anything a deletion log has not caught up with yet goes to the last author.
//
// `since` must be a snapshot of this document taken after its starting state was applied.
[[nodiscard]] std::vector<Stage> attributedStages(const ProjectDoc &doc, const Snapshot &since);

// The document's texts as of a snapshot of it.
[[nodiscard]] Texts textsAtSnapshot(const ProjectDoc &doc, const Snapshot &snapshot);

// The authors with changes since the snapshot, in order.
[[nodiscard]] std::vector<Author> changedAuthors(const ProjectDoc &doc, const Snapshot &since);

} // namespace peertype::doc
