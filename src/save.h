#pragma once
// A saved game, in either of its two formats, seen as one thing. Both implementations keep the file as it was read
// and change only what is set: the original's .SAV byte for byte, the port's JSON document value by value.
#include "core/error.h"
#include "games/common/combat/ship_systems.h"
#include "games/common/trade/trade.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ss_edit {

using starspeed::games::combat::ship_systems;
using starspeed::games::trade::price_row;
template <class T> using result = starspeed::core::result<T>;

enum class supply { fuel, missiles, pods };

constexpr int resource_count = 4;
constexpr int deposits_per_system = 11;
constexpr std::uint8_t no_deposit = 0xFF, mined_bit = 0x10, colony_site = 4;

/// A system's 36 bytes of state hold its bodies in three rows of eleven: temperature, atmosphere and kind of planet.
constexpr int state_temperature = 0, state_atmosphere = 11, state_planet = 22;
/// An unset byte of those rows (no planet; or a planet that has no temperature and atmosphere).
constexpr std::uint8_t no_planet = 0xFF, terrestrial = 0;

/// Which fitting each of a group's records in a .SAV is (the order the engine room lists its boxes).
constexpr std::array<std::array<int, 13>, 5> record_slot{{
    {3, 2, 0, 1, 8, 9, 6, 7, 5, 4, 0, 0, 0},
    {2, 0, 1, 5, 3, 4, 8, 6, 7, 10, 9, 11, 0},
    {11, 10, 8, 9, 3, 0, 2, 1, 7, 6, 4, 5, 12},
    {12, 0, 2, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11},
    {0, 1, 2, 3, 4, 5, 6, 0, 0, 0, 0, 0, 0},
}};

class save_file {
public:
    virtual ~save_file() = default;

    /// Reads a .SAV or a port save, told apart by what is in it.
    static result<std::unique_ptr<save_file>> open(const std::filesystem::path& path);
    static result<std::unique_ptr<save_file>> parse(const std::string& bytes);

    virtual bool hyperspeed() const = 0;
    virtual bool original_format() const = 0;

    virtual int get(supply s) const = 0;
    virtual void set(supply s, int value) = 0;
    virtual int resource(int r) const = 0;
    virtual void set_resource(int r, int value) = 0;

    /// The engine room. `has_ship` is false for a port save too old to hold one.
    virtual bool has_ship() const = 0;
    virtual ship_systems ship() const = 0;
    /// Writes the fittings, counts, spares and lit panels.
    virtual void set_ship(const ship_systems& ship) = 0;
    /// The tier a slot's record remembers (the spare row it was fitted from): kept only by a .SAV.
    virtual void set_slot_row(int, int, int) {}
    virtual int slot_row(int, int) const { return -1; }
    /// The kind of item a slot's record names; -1 where the file keeps no record.
    virtual int slot_column(int, int) const { return -1; }

    virtual int systems() const = 0;
    virtual std::string system_name(int i) const = 0;
    virtual int system_species(int i) const = 0;
    /// Whether the system has been taken from its owners, or left by them.
    virtual bool system_taken(int i) const = 0;
    virtual bool surveyed(int i) const = 0;
    virtual void set_surveyed(int i, bool value) = 0;
    virtual bool visited(int i) const = 0;
    virtual void set_visited(int i, bool value) = 0;
    virtual std::uint8_t deposit(int i, int k) const = 0;
    virtual void set_deposit(int i, int k, std::uint8_t value) = 0;
    /// A byte of a system's state, 0..35 (0xFF where the file keeps none). Its rows are the `state_` constants.
    virtual std::uint8_t state(int i, int at) const = 0;
    virtual void set_state(int i, int at, std::uint8_t value) = 0;
    virtual int current_system() const = 0;
    /// Puts the ship at a system (and its place in space there).
    virtual void set_current_system(int i) = 0;
    virtual int destination() const = 0;
    virtual void set_destination(int i) = 0;

    /// A byte of a species' record (species 2 and up, offsets 0..28).
    virtual int species_byte(int species, int offset) const = 0;
    virtual void set_species_byte(int species, int offset, int value) = 0;
    /// What a species sells and buys, if the file holds it: a .SAV holds every species's, a port save only those that
    /// differ from the program's.
    virtual std::optional<price_row> prices(int species) const = 0;

    /// The names the file itself gives (the port writes them): items by number, species from species 2. Empty if none.
    virtual std::vector<std::string> item_names() const { return {}; }
    virtual std::vector<std::string> species_names() const { return {}; }

    /// Takes the resource goal another save tells for this save's cluster, for a file that does not hold it.
    void borrow_goal(const save_file& other) {
        if (other.hyperspeed() == hyperspeed() && other.cluster() == cluster())
            borrowed_goal_ = {cluster(), other.goal()};
    }

    virtual int cluster() const = 0;
    /// How many of each resource the expedition asks for.
    virtual int goal() const;
    /// The later game's note that a colony has been founded; -1 where the file has none.
    virtual int colony_flag() const { return -1; }
    virtual void set_colony_flag(int) {}
    virtual bool congratulated() const = 0;
    virtual void set_congratulated(bool value) = 0;

    /// The whole file as it would be written now; `restore` takes such a text back (undo).
    virtual std::string bytes() const = 0;
    virtual result<void> restore(const std::string& bytes) = 0;

protected:
    std::optional<std::pair<int, int>> borrowed_goal_; ///< the cluster it is of, and the goal
};

/// Writes `save` over `path`: the file as it was is copied aside first (the copy's path is returned), and the new one
/// takes its place in one step. Refuses if the file is no longer what `expected` says it was.
result<std::filesystem::path> write_save_file(const save_file& save, const std::filesystem::path& path,
                                              const std::string& expected, bool force = false);

result<std::string> read_file(const std::filesystem::path& path);

} // namespace ss_edit
