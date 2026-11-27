#include "doc/attribution.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>

namespace peertype::doc {
namespace {

std::uint32_t clockAt(const StateVector &state, std::uint64_t client) {
    const auto found = state.find(client);
    return found == state.end() ? 0 : found->second;
}

// The clients that inserted or deleted something since the snapshot.
std::set<std::uint64_t> changedClients(const Snapshot &now, const Snapshot &since,
                                       const std::map<std::uint64_t, IdSet> &deletions) {
    std::set<std::uint64_t> changed;
    for (const auto &[client, clock] : now.state)
        if (clock > clockAt(since.state, client))
            changed.insert(client);
    for (const auto &[client, deleted] : deletions)
        if (!since.deleted.containsAll(deleted))
            changed.insert(client);
    return changed;
}

struct Person {
    Author author;
    qint64 joined{0};
};

std::vector<Author> groupAuthors(const std::set<std::uint64_t> &changed,
                                 const std::map<std::uint64_t, ClientInfo> &clients) {
    std::vector<Person> people;
    Person unknown{{QStringLiteral("Unknown"), QString(), {}}, 0};
    for (const std::uint64_t client : changed) {
        const auto info = clients.find(client);
        if (info == clients.end()) {
            unknown.author.clients.push_back(client);
            continue;
        }
        const auto same = std::find_if(people.begin(), people.end(), [&](const Person &p) {
            return p.author.name == info->second.name && p.author.email == info->second.email;
        });
        if (same == people.end()) {
            people.push_back(
                {{info->second.name, info->second.email, {client}}, info->second.registered});
        } else {
            same->author.clients.push_back(client);
            same->joined = std::min(same->joined, info->second.registered);
        }
    }
    std::stable_sort(people.begin(), people.end(),
                     [](const Person &a, const Person &b) { return a.joined < b.joined; });
    std::vector<Author> authors;
    for (Person &person : people)
        authors.push_back(std::move(person.author));
    if (!unknown.author.clients.empty())
        authors.push_back(std::move(unknown.author));
    return authors;
}

// What is deleted when only `included` clients' changes since `since` count.
IdSet stageDeletions(const Snapshot &now, const Snapshot &since,
                     const std::map<std::uint64_t, IdSet> &deletions,
                     const std::set<std::uint64_t> &included) {
    IdSet deleted = since.deleted;
    for (const auto &[client, set] : deletions)
        if (included.contains(client))
            deleted.add(set);
    // Insertions by everyone else count as deleted: the state vector stays complete, so
    // Yrs never meets an item whose neighbours are missing.
    for (const auto &[client, clock] : now.state)
        if (!included.contains(client))
            deleted.add(client, {clockAt(since.state, client), clock});
    return deleted;
}

Texts renderAt(const ProjectDoc &doc, const Snapshot &snapshot) {
    const QByteArray update = doc.updateAt(snapshot);
    if (update.isEmpty())
        throw std::runtime_error("Yrs could not render the document at a snapshot");
    ProjectDoc rendered;
    if (!rendered.apply(update))
        throw std::runtime_error("Yrs could not read the document at a snapshot");
    return rendered.texts();
}

} // namespace

Texts textsAtSnapshot(const ProjectDoc &doc, const Snapshot &snapshot) {
    return renderAt(doc, snapshot);
}

std::vector<Author> changedAuthors(const ProjectDoc &doc, const Snapshot &since) {
    return groupAuthors(changedClients(doc.snapshot(), since, doc.deletions()), doc.clients());
}

std::vector<Stage> attributedStages(const ProjectDoc &doc, const Snapshot &since) {
    const Snapshot now = doc.snapshot();
    const std::map<std::uint64_t, IdSet> deletions = doc.deletions();
    const std::vector<Author> authors =
        groupAuthors(changedClients(now, since, deletions), doc.clients());
    std::vector<Stage> stages;
    Texts previous = renderAt(doc, since);
    std::set<std::uint64_t> included;
    for (const Author &author : authors) {
        included.insert(author.clients.begin(), author.clients.end());
        const Snapshot stage{now.state, stageDeletions(now, since, deletions, included)};
        Texts texts = renderAt(doc, stage);
        if (texts == previous)
            continue; // only metadata, or changes someone else undid
        previous = texts;
        stages.push_back({author, std::move(texts)});
    }
    Texts current = doc.texts();
    if (current == previous)
        return stages;
    if (!stages.empty())
        stages.back().texts = std::move(current);
    else if (!authors.empty())
        stages.push_back({authors.back(), std::move(current)});
    return stages;
}

} // namespace peertype::doc
