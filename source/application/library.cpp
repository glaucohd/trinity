#include "application/library.hpp"

#include <algorithm>
#include <map>
#include <utility>

namespace trinity {

namespace {
unsigned char fold(unsigned char c) {
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

bool sameLetter(char a, char b) { return fold(a) == fold(b); }

// As the card compares names. In UTF-8 the accented letters of Latin-1 are 0xC3 and a byte 0x20 apart.
bool sameFileName(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    const auto letter = [](const std::string& name, std::size_t i) {
        const auto c = static_cast<unsigned char>(name[i]);
        const bool accented = i > 0 && static_cast<unsigned char>(name[i - 1]) == 0xC3 && c >= 0x80 && c <= 0x9E && c != 0x97;
        return accented ? static_cast<unsigned char>(c + 0x20) : fold(c);
    };
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (letter(a, i) != letter(b, i)) return false;
    }
    return true;
}

bool byName(const GameEntry* left, const GameEntry* right) {
    const char letterA = indexLetter(left->displayName), letterB = indexLetter(right->displayName);
    if (letterA != letterB) return letterA < letterB;
    const auto& a = left->displayName;
    const auto& b = right->displayName;
    const auto diff = std::mismatch(a.begin(), a.end(), b.begin(), b.end(), sameLetter);
    if (diff.first != a.end() && diff.second != b.end()) {
        return fold(*diff.first) < fold(*diff.second);
    }
    if (a.size() != b.size()) return a.size() < b.size();
    return left->id < right->id;
}

template <class Entries>
auto withId(Entries& entries, const std::string& id) {
    return std::find_if(entries.begin(), entries.end(), [&](const GameEntry& e) { return e.id == id; });
}
}  // namespace

char indexLetter(const std::string& name) {
    const auto byte = [&](std::size_t i) { return i < name.size() ? static_cast<unsigned char>(name[i]) : 0; };
    const int first = fold(static_cast<unsigned char>(byte(0)));
    if (first >= 'a' && first <= 'z') return static_cast<char>(first - 'a' + 'A');
    if (first == 0xC3) {  // the accented capitals of Latin-1, then the same small ones
        constexpr char kPlain[] = "AAAAAAACEEEEIIIIDNOOOOO#OUUUUY##";
        const int second = byte(1);
        if (second >= 0x80 && second <= 0xBF) return kPlain[(second - 0x80) % 32];
    }
    return '#';
}

std::string_view withoutRegion(std::string_view name) {
    constexpr std::string_view kWords[] = {"usa", "us", "europe", "eur", "eu", "japan", "jpn", "world", "australia", "korea", "china",
                                           "brazil", "brasil", "br", "pt", "ptbr", "en", "es", "fr", "de", "it", "nl", "ja", "sv", "da", "no", "fi"};
    const auto known = [&](std::string_view word) {
        return std::any_of(std::begin(kWords), std::end(kWords), [&](std::string_view other) {
            return word.size() == other.size() && std::equal(word.begin(), word.end(), other.begin(), sameLetter);
        });
    };
    while (!name.empty() && name.back() == ')') {
        const auto open = name.rfind(" (");
        if (open == name.npos || open == 0) break;
        std::string_view inside = name.substr(open + 2, name.size() - open - 3);
        const bool revision = inside.size() > 4 && std::equal(inside.begin(), inside.begin() + 4, "rev ", sameLetter);
        bool region = !inside.empty();
        while (!revision && region && !inside.empty()) {
            const auto end = inside.find_first_of(",-+ ");
            const auto word = inside.substr(0, end);
            region = word.empty() || known(word);
            inside.remove_prefix(end == inside.npos ? inside.size() : end + 1);
        }
        if (!revision && !region) break;
        name = name.substr(0, open);
    }
    return name;
}

void Library::upsert(GameEntry entry) {
    auto found = withId(entries_, entry.id);
    if (found != entries_.end()) {
        entry.favorite = found->favorite;
        *found = std::move(entry);
        return;
    }
    auto pos = std::lower_bound(favorites_.begin(), favorites_.end(), entry.id);
    if (pos != favorites_.end() && *pos == entry.id) {
        entry.favorite = true;
    } else if (entry.favorite) {
        favorites_.insert(pos, entry.id);
    }
    entries_.push_back(std::move(entry));
}

bool Library::keepOnly(const std::set<std::string>& ids) {
    const auto gone = std::remove_if(entries_.begin(), entries_.end(), [&](const GameEntry& entry) { return !ids.count(entry.id); });
    const bool any = gone != entries_.end();
    entries_.erase(gone, entries_.end());
    return any;
}

void Library::forget(const std::string& id) {
    const auto entry = withId(entries_, id);
    if (entry != entries_.end()) entries_.erase(entry);
}

namespace {

bool sharesName(const GameEntry& other, const GameEntry& game) {
    return other.platform == Platform::Gba && other.id != game.id && other.availability != Availability::Missing &&
           sameFileName(other.displayName, game.displayName);
}

// Without "sdmc:" and without the last bar.
std::string folderOf(const std::string& path) {
    const std::size_t root = path.find('/');
    return root == std::string::npos ? std::string() : path.substr(root, path.rfind('/') - root);
}

}  // namespace

bool Library::sharesSaveName(const GameEntry& game) const {
    return std::any_of(entries_.begin(), entries_.end(), [&](const GameEntry& other) { return sharesName(other, game); });
}

std::string Library::folderApart(const GameEntry& game) const {
    constexpr std::size_t kBefore = 8;  // letters shown before the first different one
    const std::string folder = folderOf(game.path);
    std::vector<std::string> others;
    std::size_t equal = 0;  // to the most similar one: what tells those two apart has to be on the screen
    for (const GameEntry& other : entries_) {
        if (!sharesName(other, game)) continue;
        others.push_back(folderOf(other.path));
        const std::string& theirs = others.back();
        std::size_t same = 0;
        while (same < folder.size() && same < theirs.size() && folder[same] == theirs[same]) ++same;
        equal = std::max(equal, same);
    }
    if (others.empty()) return "";
    if (folder.empty()) return "/";
    std::size_t from = (equal == 0 ? 0 : folder.rfind('/', equal - 1)) + 1;
    // "/P/USA" is not "/Q/USA": go up until no other folder ends the same way.
    const auto repeated = [&] {
        const std::string end = folder.substr(from - 1);
        return std::any_of(others.begin(), others.end(), [&](const std::string& other) {
            return other != folder && other.size() >= end.size() && other.compare(other.size() - end.size(), end.size(), end) == 0;
        });
    };
    bool higher = false;
    while (from > 1 && repeated()) from = folder.rfind('/', from - 2) + 1, higher = true;
    if (higher) return folder.substr(from);
    if (equal <= from + kBefore) return folder.substr(from);
    from = equal - kBefore;
    while (from > 0 && (static_cast<unsigned char>(folder[from]) & 0xC0) == 0x80) --from;  // never inside a letter
    return "..." + folder.substr(from);
}

std::set<std::string> Library::twins(const GameEntry& game) const {
    std::set<std::string> ids;
    for (const GameEntry& other : entries_) {
        if (sharesName(other, game)) ids.insert(other.id);
    }
    return ids;
}

std::vector<std::size_t> Library::foldersPart(const GameEntry& game) const {
    const std::string folder = wholeFolder(game.path);
    std::set<std::size_t> marks;
    for (const GameEntry& other : entries_) {
        if (!sharesName(other, game)) continue;
        const std::string theirs = wholeFolder(other.path);
        std::size_t same = 0;
        while (same < folder.size() && same < theirs.size() && folder[same] == theirs[same]) ++same;
        marks.insert(same);
    }
    return {marks.begin(), marks.end()};
}

std::string wholeFolder(const std::string& path) { return folderOf(path) + "/"; }

std::string aroundMarks(const std::string& text, const std::vector<std::size_t>& marks, std::size_t letters) {
    const auto inside = [&](std::size_t at) { return at < text.size() && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80; };
    std::string kept;
    std::size_t end = 0;  // of what was already looked at
    for (const std::size_t mark : marks) {
        std::size_t from = mark > letters ? mark - letters : 0;
        while (from > 0 && inside(from)) --from;  // never half a letter
        std::size_t to = std::min(text.size(), mark + letters);
        while (inside(to)) ++to;
        if (from > end + 3) kept += "...";
        else from = end;  // the dots would take as much room as the letters
        if (to > from) kept += text.substr(from, to - from), end = to;
    }
    return end + 3 < text.size() ? kept + "..." : kept + text.substr(end);
}

void Library::setFavorites(const std::vector<std::string>& ids) {
    favorites_ = ids;
    std::sort(favorites_.begin(), favorites_.end());
    favorites_.erase(std::unique(favorites_.begin(), favorites_.end()), favorites_.end());
    for (auto& entry : entries_) {
        entry.favorite = std::binary_search(favorites_.begin(), favorites_.end(), entry.id);
    }
}

bool Library::toggleFavorite(const std::string& id) {
    auto entry = withId(entries_, id);
    if (entry == entries_.end()) return false;
    auto pos = std::lower_bound(favorites_.begin(), favorites_.end(), id);
    if (entry->favorite) {
        favorites_.erase(pos);
    } else {
        favorites_.insert(pos, id);
    }
    entry->favorite = !entry->favorite;
    return entry->favorite;
}

std::vector<std::string> Library::favorites() const { return favorites_; }

void Library::setRecent(std::vector<std::string> ids) {
    recent_ = std::move(ids);
    if (recent_.size() > kMostRecent) recent_.resize(kMostRecent);
}

void Library::markPlayed(const std::string& id) {
    recent_.erase(std::remove(recent_.begin(), recent_.end(), id), recent_.end());
    recent_.insert(recent_.begin(), id);
    if (recent_.size() > kMostRecent) recent_.resize(kMostRecent);
}

std::size_t Library::count(Platform platform) const {
    return std::count_if(entries_.begin(), entries_.end(),
                         [platform](const GameEntry& e) { return e.platform == platform; });
}

const GameEntry* Library::find(const std::string& id) const {
    const auto found = withId(entries_, id);
    return found == entries_.end() ? nullptr : &*found;
}

std::vector<const GameEntry*> Library::query(const LibraryFilter& filter) const {
    std::vector<const GameEntry*> result;
    const auto played = [&](const GameEntry& entry) { return std::find(recent_.begin(), recent_.end(), entry.id); };
    for (const auto& entry : entries_) {
        if (filter.recentOnly && played(entry) == recent_.end()) continue;
        if (filter.platform && entry.platform != *filter.platform) continue;
        if (filter.favoritesOnly && !entry.favorite) continue;
        const auto& name = entry.displayName;
        const auto& term = filter.search;
        if (!term.empty() && std::search(name.begin(), name.end(), term.begin(), term.end(), sameLetter) == name.end()) {
            continue;
        }
        result.push_back(&entry);
    }
    if (filter.recentOnly) {
        std::sort(result.begin(), result.end(), [&](const GameEntry* a, const GameEntry* b) { return played(*a) < played(*b); });
    } else {
        std::sort(result.begin(), result.end(), byName);
    }
    return result;
}

std::vector<std::string> Library::titles(const std::vector<const GameEntry*>& games) const {
    std::map<std::string_view, int> uses;
    for (const auto& entry : entries_) {
        if (entry.platform == Platform::Gba) ++uses[withoutRegion(entry.displayName)];
    }
    std::vector<std::string> result;
    result.reserve(games.size());
    for (const GameEntry* game : games) {
        const std::string_view title = withoutRegion(game->displayName);
        result.emplace_back(uses[title] > 1 ? std::string_view(game->displayName) : title);
    }
    return result;
}

}  // namespace trinity
