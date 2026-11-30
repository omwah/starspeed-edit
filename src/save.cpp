#include "save.h"

#include "formats/original/sav.h"
#include "games/common/old_names.h"
#include "games/common/survey/survey.h"
#include "games/common/world/world_fields.h"
#include "games/common/world/world_save.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <fcntl.h>
#include <fstream>
#include <unistd.h>

namespace ss_edit {

using starspeed::core::errc;
using starspeed::core::fail;
namespace formats = starspeed::formats;
namespace common = starspeed::games::common;
using F = formats::original_save;
using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

// Where the five groups sit in the ship's 167 bytes: two bytes between groups are not in a .SAV.
constexpr std::array<std::size_t, 5> group_bytes{30, 36, 39, 39, 21};

class sav_save final : public save_file {
public:
    static result<std::unique_ptr<save_file>> make(const std::string& text) {
        auto out = std::make_unique<sav_save>();
        auto loaded = out->restore(text);
        if (!loaded)
            return std::unexpected(loaded.error());
        return std::unique_ptr<save_file>(std::move(out));
    }

    result<void> restore(const std::string& text) override {
        const std::vector<std::uint8_t> data(text.begin(), text.end());
        auto parsed = formats::parse_sav(data);
        if (!parsed)
            return std::unexpected(parsed.error());
        data_ = data;
        version_ = parsed->version;
        n_ = parsed->cluster.systems.size();
        std::size_t at = 4 + n_ * 97;
        for (std::size_t f = 0; f < F::field_count; ++f) {
            at_[f] = at;
            const auto [size, count] = formats::sav_field_shape(static_cast<F::field>(f), version_);
            at += std::size_t{size} * count;
        }
        if (at > data_.size())
            return fail(errc::bad_format, "saved game: shorter than its blocks");
        if (u8(at_[F::current_system]) >= n_)
            return fail(errc::bad_format, "saved game: the ship is at a system the cluster lacks");
        return {};
    }

    bool hyperspeed() const override { return version_ == 3; }
    bool original_format() const override { return true; }

    int get(supply s) const override { return u16(at_[supply_field(s)]); }
    void set(supply s, int v) override { put16(at_[supply_field(s)], v); }
    int resource(int r) const override { return u16(at_[F::resource_counts] + 2u * r); }
    void set_resource(int r, int v) override { put16(at_[F::resource_counts] + 2u * r, v); }

    bool has_ship() const override { return true; }
    ship_systems ship() const override {
        ship_systems s;
        std::size_t raw = 0;
        for (std::size_t g = 0; g < 5; ++g) {
            for (std::size_t i = 0; i < group_bytes[g]; ++i)
                s.raw[raw++] = data_[at_[F::ship_group_0 + g] + i];
            if (g == 2 || g == 3)
                ++raw;
        }
        for (std::size_t k = 0; k < s.kind_counts.size(); ++k)
            s.kind_counts[k] = data_[at_[F::kind_counts] + k];
        for (std::size_t k = 0; k < s.spares.size(); ++k)
            s.spares[k] = static_cast<std::int16_t>(u16(at_[F::spares] + 2 * k));
        for (std::size_t k = 0; k < s.flash.size(); ++k)
            s.flash[k] = static_cast<std::int16_t>(u16(at_[F::eight_words] + 2 * k));
        return s;
    }
    void set_ship(const ship_systems& s) override {
        std::size_t raw = 0;
        for (std::size_t g = 0; g < 5; ++g) {
            for (std::size_t i = 0; i < group_bytes[g]; ++i)
                data_[at_[F::ship_group_0 + g] + i] = s.raw[raw++];
            if (g == 2 || g == 3)
                ++raw;
        }
        for (std::size_t k = 0; k < s.kind_counts.size(); ++k)
            data_[at_[F::kind_counts] + k] = s.kind_counts[k];
        for (std::size_t k = 0; k < s.spares.size(); ++k)
            put16(at_[F::spares] + 2 * k, s.spares[k]);
        for (std::size_t k = 0; k < s.flash.size(); ++k)
            put16(at_[F::eight_words] + 2 * k, s.flash[k]);
    }
    void set_slot_row(int group, int slot, int row) override {
        if (const auto at = slot_record(group, slot))
            data_[at + (version_ == 3 ? 1 : 15)] = static_cast<std::uint8_t>(row);
    }
    int slot_row(int group, int slot) const override {
        const auto at = slot_record(group, slot);
        return at ? data_[at + (version_ == 3 ? 1 : 15)] : -1;
    }
    int slot_column(int group, int slot) const override {
        const auto at = slot_record(group, slot);
        return at ? data_[at + (version_ == 3 ? 0 : 14)] : -1;
    }

    int systems() const override { return static_cast<int>(n_); }
    std::string system_name(int i) const override {
        std::string name;
        for (std::size_t k = 14; k < 44 && data_[record(i) + k] != 0; ++k)
            name += static_cast<char>(data_[record(i) + k]);
        return name;
    }
    int system_species(int i) const override { return data_[record(i) + 10]; }
    bool system_taken(int i) const override { return data_[record(i) + 47] != 0; }
    bool surveyed(int i) const override { return data_[record(i) + 46] != 0; }
    void set_surveyed(int i, bool v) override { data_[record(i) + 46] = v ? 1 : 0; }
    bool visited(int i) const override { return data_[record(i) + 45] != 0; }
    void set_visited(int i, bool v) override { data_[record(i) + 45] = v ? 1 : 0; }
    std::uint8_t deposit(int i, int k) const override { return data_[deposits(i) + k]; }
    void set_deposit(int i, int k, std::uint8_t v) override { data_[deposits(i) + k] = v; }
    // (The states follow the system records, 36 bytes each.)
    std::uint8_t state(int i, int at) const override { return data_[state_of_system(i) + at]; }
    void set_state(int i, int at, std::uint8_t v) override { data_[state_of_system(i) + at] = v; }
    int current_system() const override { return u8(at_[F::current_system]); }
    void set_current_system(int i) override {
        data_[at_[F::current_system]] = static_cast<std::uint8_t>(i);
        constexpr std::array<F::field, 3> place{F::first_unknown, F::second_unknown, F::third_unknown};
        for (std::size_t a = 0; a < 3; ++a)
            put16(at_[place[a]], u16(record(i) + 2 * a));
    }
    int destination() const override { return u8(at_[F::destination]); }
    void set_destination(int i) override { data_[at_[F::destination]] = static_cast<std::uint8_t>(i); }

    int species_byte(int species, int offset) const override { return data_[species_at(species, offset)]; }
    void set_species_byte(int species, int offset, int v) override {
        data_[species_at(species, offset)] = static_cast<std::uint8_t>(v);
    }
    std::optional<price_row> prices(int species) const override {
        const auto at = at_[F::prices] + 46u * static_cast<std::size_t>(species - 2);
        auto row = price_row::from_bytes(std::span<const std::uint8_t>(data_).subspan(at, 46));
        return row ? std::optional(*row) : std::nullopt;
    }

    int cluster() const override { return u16(at_[F::last_system_state]); }
    int goal() const override {
        const int c = cluster();
        // (The file keeps the first three entries; the later game's other two are the program's own.)
        if (c >= 0 && c < 3)
            return u16(at_[F::triple] + 2u * c);
        if (borrowed_goal_ && borrowed_goal_->first == c)
            return borrowed_goal_->second;
        return hyperspeed() ? save_file::goal() : 10;
    }
    int colony_flag() const override { return version_ == 3 ? u16(at_[F::unknown_g]) : -1; }
    void set_colony_flag(int v) override {
        if (version_ == 3)
            put16(at_[F::unknown_g], v);
    }
    bool congratulated() const override { return u16(at_[F::congratulated]) != 0; }
    void set_congratulated(bool v) override { put16(at_[F::congratulated], v ? 1 : 0); }

    std::string bytes() const override { return {data_.begin(), data_.end()}; }

private:
    // Where a slot's record is (0: nowhere). The records are in blocks for groups 1, 2, 3, 4, 0: sixteen bytes each in
    // the first game, two in the second.
    std::size_t slot_record(int group, int slot) const {
        const std::size_t block = F::hold_a + static_cast<std::size_t>(group == 0 ? 4 : group - 1);
        const auto [size, count] = formats::sav_field_shape(static_cast<F::field>(block), version_);
        for (std::size_t i = 0; i < count; ++i)
            if (record_slot[static_cast<std::size_t>(group)][i] == slot)
                return at_[block] + i * size;
        return 0;
    }
    static F::field supply_field(supply s) {
        return s == supply::fuel ? F::fuel : s == supply::missiles ? F::missiles : F::engine_class;
    }
    std::uint8_t u8(std::size_t at) const { return data_[at]; }
    std::uint16_t u16(std::size_t at) const {
        return static_cast<std::uint16_t>(data_[at] | data_[at + 1] << 8);
    }
    void put16(std::size_t at, int v) {
        data_[at] = static_cast<std::uint8_t>(v & 0xff);
        data_[at + 1] = static_cast<std::uint8_t>((v >> 8) & 0xff);
    }
    std::size_t record(int i) const { return 4 + 50u * static_cast<std::size_t>(i); }
    std::size_t state_of_system(int i) const { return 4 + n_ * 50 + 36u * static_cast<std::size_t>(i); }
    std::size_t deposits(int i) const { return 4 + n_ * 86 + 11u * static_cast<std::size_t>(i); }
    std::size_t species_at(int species, int offset) const {
        return at_[F::species_records] + 29u * static_cast<std::size_t>(species - 2) + static_cast<std::size_t>(offset);
    }

    std::vector<std::uint8_t> data_;
    std::uint16_t version_ = 0;
    std::size_t n_ = 0;
    std::array<std::size_t, F::field_count> at_{};
};

class port_save final : public save_file {
public:
    static result<std::unique_ptr<save_file>> make(const std::string& text) {
        auto out = std::make_unique<port_save>();
        auto loaded = out->restore(text);
        if (!loaded)
            return std::unexpected(loaded.error());
        return std::unique_ptr<save_file>(std::move(out));
    }

    result<void> restore(const std::string& text) override {
        auto doc = json::parse(text, nullptr, false);
        if (doc.is_discarded() || !doc.is_object() || doc.value("format", "") != "starspeed-save")
            return fail(errc::bad_format, "not a saved game");
        const int version = doc.value("version", 0);
        if (version < 1 || version > starspeed::save::save_format_version)
            return fail(errc::unsupported, "a saved game of a version this editor does not know");
        const std::string game = doc.value("game", "");
        if (!game.starts_with("lightspeed") && !game.starts_with("hyperspeed"))
            return fail(errc::unsupported, "a saved game of another game: " + game);
        // (The port's own reader is the judge of whether the document is whole.)
        {
            auto serializers = starspeed::games::world_serializers();
            entt::registry scratch;
            // (It reads the present names: an older save is given them first, in a copy.)
            auto present = doc;
            if (version == 1)
                starspeed::games::old_names::convert_version_1_save(present);
            auto read = starspeed::save::read_save(present, serializers, scratch);
            if (!read)
                return std::unexpected(read.error());
        }
        doc_ = std::move(doc);
        old_names_ = version == 1;
        hyperspeed_ = game.starts_with("hyperspeed");
        player_ = -1;
        std::vector<std::pair<int, int>> found; // (place in the cluster file, entity)
        auto& entities = doc_["entities"];
        for (int e = 0; e < static_cast<int>(entities.size()); ++e) {
            if (entities[e].contains("player_tag"))
                player_ = e;
            if (entities[e].contains("star_system_info") && entities[e].contains("system_deposits"))
                found.emplace_back(entities[e]["star_system_info"].value("index", e), e);
        }
        if (player_ < 0 || found.empty())
            return fail(errc::bad_format, "saved game: no player or no star systems");
        std::sort(found.begin(), found.end());
        order_.clear();
        for (const auto& [index, e] : found)
            order_.push_back(e);
        return {};
    }

    bool hyperspeed() const override { return hyperspeed_; }
    bool original_format() const override { return false; }

    int get(supply s) const override {
        const auto& p = doc_["entities"][player_];
        if (s == supply::pods)
            return p.contains("mining_hold") ? p["mining_hold"].value("pods", 0)
                                             : starspeed::games::survey::starting_pods;
        const char* key = s == supply::fuel ? "fuel" : "missiles";
        return p.contains("ship_cargo") ? p["ship_cargo"].value(key, 0) : 0;
    }
    void set(supply s, int v) override {
        auto& p = player();
        if (s == supply::pods) {
            if (!p.contains("mining_hold"))
                p["mining_hold"] = {{"pods", v}, {"stock", std::array<int, 5>{}}};
            p["mining_hold"]["pods"] = v;
            return;
        }
        if (p.contains("ship_cargo"))
            p["ship_cargo"][s == supply::fuel ? "fuel" : "missiles"] = v;
    }
    int resource(int r) const override {
        const auto& p = doc_["entities"][player_];
        return p.contains("ship_cargo") ? p["ship_cargo"]["resources"][r].get<int>() : 0;
    }
    void set_resource(int r, int v) override {
        if (player().contains("ship_cargo"))
            player()["ship_cargo"]["resources"][r] = v;
    }

    bool has_ship() const override {
        if (!doc_.contains("ship"))
            return false;
        const auto& s = doc_["ship"];
        const auto sized = [&](const char* key, std::size_t n) {
            return s.contains(key) && s[key].is_array() && s[key].size() == n;
        };
        return sized("raw", ship_systems::length) && sized("kinds", ship_systems::kinds) &&
               sized("spares", ship_systems::spare_cells) && sized("flash", 8);
    }
    ship_systems ship() const override {
        ship_systems out;
        if (!has_ship())
            return out;
        const auto fill = [&](const char* key, auto& into) {
            for (std::size_t i = 0; i < into.size(); ++i)
                into[i] = static_cast<std::remove_reference_t<decltype(into[i])>>(doc_["ship"][key][i].get<int>());
        };
        fill("raw", out.raw);
        fill("kinds", out.kind_counts);
        fill("spares", out.spares);
        fill("flash", out.flash);
        return out;
    }
    void set_ship(const ship_systems& s) override {
        if (!has_ship())
            return;
        const auto before = ship();
        const auto put = [&](const char* key, const auto& from) {
            for (std::size_t i = 0; i < from.size(); ++i)
                doc_["ship"][key][i] = static_cast<int>(from[i]);
        };
        put("raw", s.raw);
        put("kinds", s.kind_counts);
        put("spares", s.spares);
        put("flash", s.flash);
        // The cargo keeps its own count of the seventeen components and the data casings, by item.
        auto& p = player();
        if (p.contains("ship_cargo"))
            for (std::size_t item = 0; item < p["ship_cargo"]["components"].size() && item < cells_.size(); ++item)
                if (s.spares[cells_[item]] != before.spares[cells_[item]])
                    p["ship_cargo"]["components"][item] = static_cast<int>(s.spares[cells_[item]]);
    }

    int systems() const override { return static_cast<int>(order_.size()); }
    std::string system_name(int i) const override { return info(i).value("name", ""); }
    int system_species(int i) const override { return info(i).value(named("species"), 0); }
    bool system_taken(int i) const override { return info(i)["trailer"][3].get<int>() != 0; }
    bool surveyed(int i) const override { return info(i)["trailer"][2].get<int>() != 0; }
    void set_surveyed(int i, bool v) override { system(i)["star_system_info"]["trailer"][2] = v ? 1 : 0; }
    bool visited(int i) const override { return info(i)["trailer"][1].get<int>() != 0; }
    void set_visited(int i, bool v) override { system(i)["star_system_info"]["trailer"][1] = v ? 1 : 0; }
    std::uint8_t deposit(int i, int k) const override {
        return static_cast<std::uint8_t>(doc_["entities"][order_[i]]["system_deposits"][k].get<int>());
    }
    void set_deposit(int i, int k, std::uint8_t v) override { system(i)["system_deposits"][k] = v; }
    std::uint8_t state(int i, int at) const override {
        const auto& e = doc_["entities"][order_[i]];
        return e.contains("system_state") ? static_cast<std::uint8_t>(e["system_state"][at].get<int>()) : no_planet;
    }
    void set_state(int i, int at, std::uint8_t v) override {
        if (system(i).contains("system_state"))
            system(i)["system_state"][at] = v;
    }
    int current_system() const override {
        const auto& p = doc_["entities"][player_];
        if (p.contains("location")) {
            const int e = p["location"].value("system", -1);
            for (int i = 0; i < systems(); ++i)
                if (order_[i] == e)
                    return i;
        }
        return 0;
    }
    void set_current_system(int i) override {
        player()["location"]["system"] = order_[i];
        if (doc_.contains("ship")) {
            doc_["ship"]["space"] = {info(i).value("x", 0), info(i).value("y", 0), info(i).value("z", 0)};
            doc_["ship"]["adrift"] = false;
        }
    }
    int destination() const override {
        const int chosen = static_cast<int>(variable("chart.selected", 0));
        return chosen > 0 && chosen <= systems() ? chosen - 1 : current_system();
    }
    void set_destination(int i) override { set_variable("chart.selected", i + 1); }

    int species_byte(int species, int offset) const override {
        return static_cast<int>(variable(named(common::species_field(species, static_cast<unsigned>(offset))), 0));
    }
    void set_species_byte(int species, int offset, int v) override {
        set_variable(named(common::species_field(species, static_cast<unsigned>(offset))), v);
        if (offset == 8) // (a treaty is also kept under the species's number)
            set_variable("treaty." + std::to_string(species), v != 0 ? 1 : 0);
    }
    std::optional<price_row> prices(int species) const override {
        const auto all = doc_.find("prices");
        if (all == doc_.end() || !all->is_object())
            return std::nullopt;
        const auto found = all->find(std::to_string(species - 2));
        if (found == all->end() || !found->is_array() || found->size() != 46)
            return std::nullopt;
        std::array<std::uint8_t, 46> bytes{};
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            if (!(*found)[i].is_number_integer())
                return std::nullopt;
            bytes[i] = static_cast<std::uint8_t>((*found)[i].get<int>());
        }
        auto row = price_row::from_bytes(bytes);
        return row ? std::optional(*row) : std::nullopt;
    }

    int cluster() const override { return doc_.value("cluster", 1); }
    int goal() const override {
        if (const auto about = doc_.find("about"); about != doc_.end() && about->contains("resource_goal"))
            return about->at("resource_goal").get<int>();
        // (A save made before the port wrote it. The later game's second cluster can raise its goal in play.)
        const int raise = hyperspeed_ && cluster() == 2 ? static_cast<int>(variable("goal.raise", 0)) : 0;
        return save_file::goal() + raise;
    }
    std::vector<std::string> item_names() const override { return about_names("item_names"); }
    std::vector<std::string> species_names() const override { return about_names(named("species_names")); }
    bool congratulated() const override { return variable("status.congratulated", 0) != 0; }
    void set_congratulated(bool v) override { set_variable("status.congratulated", v ? 1 : 0); }

    // (`dump(2)` is how the port writes its saves: keys sorted, two spaces, no newline at the end.)
    std::string bytes() const override { return doc_.dump(2); }

    /// Which spare cell each item of the cargo is.
    static constexpr std::array<std::size_t, 18> cells_{0, 1, 12, 23, 2, 3, 14, 4, 15, 5, 6, 7, 8, 19, 30, 9, 20, 10};

private:
    std::vector<std::string> about_names(const std::string& key) const {
        std::vector<std::string> out;
        if (const auto about = doc_.find("about"); about != doc_.end() && about->contains(key))
            for (const auto& name : about->at(key))
                out.push_back(name.is_string() ? name.get<std::string>() : std::string());
        return out;
    }
    // A name as this save spells it: version 1 had "race" where "species" now stands. (This holds for the names
    // used here; going back is not sound for every name.)
    std::string named(std::string name) const {
        if (old_names_)
            if (const auto at = name.find("species"); at != std::string::npos)
                name.replace(at, 7, "race");
        return name;
    }
    json& player() { return doc_["entities"][player_]; }
    json& system(int i) { return doc_["entities"][order_[i]]; }
    const json& info(int i) const { return doc_["entities"][order_[i]]["star_system_info"]; }
    std::int64_t variable(const std::string& name, std::int64_t otherwise) const {
        const auto& p = doc_["entities"][player_];
        return p.contains("variables") && p["variables"].contains(name) ? p["variables"][name].get<std::int64_t>()
                                                                        : otherwise;
    }
    void set_variable(const std::string& name, std::int64_t v) {
        player()["variables"][name] = v;
    }

    json doc_;
    bool hyperspeed_ = false;
    bool old_names_ = false; ///< a save of format version 1
    int player_ = -1;
    std::vector<int> order_; ///< the entity of each system, in the cluster file's order
};

} // namespace

int save_file::goal() const {
    // Five of each in the first cluster and ten in the second; the later game's third and fourth ask nine and four.
    const int c = cluster();
    if (hyperspeed() && (c == 3 || c == 4))
        return c == 3 ? 9 : 4;
    return c <= 0 ? 0 : c == 1 ? 5 : 10;
}

result<std::unique_ptr<save_file>> save_file::parse(const std::string& bytes) {
    const auto first = bytes.find_first_not_of(" \t\r\n");
    if (first != std::string::npos && bytes[first] == '{')
        return port_save::make(bytes);
    return sav_save::make(bytes);
}

result<std::string> read_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return fail(errc::not_found, "cannot read " + path.string());
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

result<std::unique_ptr<save_file>> save_file::open(const fs::path& path) {
    auto text = read_file(path);
    if (!text)
        return std::unexpected(text.error());
    return parse(*text);
}

result<fs::path> write_save_file(const save_file& save, const fs::path& path, const std::string& expected, bool force) {
    std::error_code ec;
    const auto target = fs::is_symlink(path, ec) ? fs::canonical(path, ec) : path;
    auto now = read_file(target);
    if (!now)
        return std::unexpected(now.error());
    if (*now != expected && !force)
        return fail(errc::invalid, target.string() + " has changed since it was read (did the game save over it?)");
    const std::string text = save.bytes();
    if (auto check = save_file::parse(text); !check)
        return std::unexpected(check.error());

    // The copy of what was there: <name>.ss-edit-<time>.bak, numbered if there is one already.
    const std::time_t t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    char stamp[32];
    std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", std::localtime(&t));
    fs::path backup = target.string() + ".ss-edit-" + stamp + ".bak";
    for (int n = 2; fs::exists(backup); ++n)
        backup = target.string() + ".ss-edit-" + stamp + "-" + std::to_string(n) + ".bak";
    fs::copy_file(target, backup, ec);
    if (ec)
        return fail(errc::io, "cannot back up to " + backup.string() + ": " + ec.message());

    const fs::path temp = target.string() + ".ss-edit-tmp";
    const int fd = ::open(temp.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
        return fail(errc::io, "cannot write " + temp.string());
    std::size_t done = 0;
    while (done < text.size()) {
        const auto n = ::write(fd, text.data() + done, text.size() - done);
        if (n <= 0)
            break;
        done += static_cast<std::size_t>(n);
    }
    const bool good = done == text.size() && ::fsync(fd) == 0;
    ::close(fd);
    if (good)
        fs::rename(temp, target, ec);
    if (!good || ec) {
        fs::remove(temp, ec);
        return fail(errc::io, "cannot write " + target.string());
    }
    return backup;
}

} // namespace ss_edit
