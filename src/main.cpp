#include "model.h"
#include "tui.h"

#include <cstdio>
#include <cstdlib>
#include <string>

using namespace ss_edit;
namespace fs = std::filesystem;

namespace {

constexpr const char* usage = R"(starspeed-edit: edit saved games of Lightspeed, Hyperspeed and the starspeed port

  ss-edit [FILE]                     the full-screen editor (with no FILE, pick from the saves found)
  ss-edit list                       the saves found
  ss-edit show FILE [SECTION]        every field with its key and value
  ss-edit set FILE KEY=VALUE...      change fields (VALUE: a number, a name, max, yes, no)
  ss-edit preset FILE NAME... [--species SPECIES]
  ss-edit presets                    the presets
  ss-edit diff FILE OTHER            the fields that differ
  ss-edit check FILE                 what is odd about a save

  --data DIR     a folder holding the game, for names and tables (also STARSPEED_DATA_LS, _HS)
  --saves DIR    the folder of saved games, in place of the port's (may be given more than once)
  --names-from SAVE  a saved game of the port, to name things (and give the goal) for a .SAV of the same game
  --dry-run      say what would change and write nothing
  --color=256|8|none    the editor's colours (also SS_EDIT_COLOR; NO_COLOR is honoured)
  --theme=dark|light    for the terminal's background (also SS_EDIT_THEME)
  --ascii               plain characters only (also SS_EDIT_ASCII=1)

Writing keeps the old file beside the new one as FILE.ss-edit-TIME.bak.
)";

int fail_with(const std::string& message, int code = 1) {
    std::fprintf(stderr, "ss-edit: %s\n", message.c_str());
    return code;
}

void print_trade(const trade_offer& offer) {
    if (!offer.known) {
        std::printf("    %-34s %s\n", "Trade", "Unknown: give the game files with --data");
        return;
    }
    const auto line = [&](const char* label, int trade_item::*price) {
        std::string text;
        for (const auto& i : offer.items)
            if (i.*price != 0)
                text += (text.empty() ? "" : ", ") + i.name + " " + std::to_string(i.*price);
        std::printf("    %-34s %s\n", label, text.empty() ? "Nothing" : text.c_str());
    };
    line("Sells", &trade_item::sells);
    line("Buys", &trade_item::buys);
}

} // namespace

// What --color and --theme say; false for a value they do not take.
bool look_option(ui::look_options& look, const std::string& name, const std::string& value) {
    if (name == "color") {
        if (value != "256" && value != "8" && value != "none")
            return false;
        look.colours = value == "256" ? ui::depth::c256 : value == "8" ? ui::depth::c8 : ui::depth::none;
        return true;
    }
    if (value != "dark" && value != "light")
        return false;
    look.light = value == "light";
    return true;
}

int main(int argc, char** argv) {
    std::vector<std::string> args;
    std::vector<fs::path> data, saves;
    std::string species;
    fs::path names_from;
    bool dry = false;
    ui::look_options look;
    for (const auto& [variable, name] : {std::pair{"SS_EDIT_COLOR", "color"}, std::pair{"SS_EDIT_THEME", "theme"}})
        if (const char* v = std::getenv(variable); v && *v && !look_option(look, name, v))
            return fail_with(std::string(variable) + " does not take " + v, 2);
    if (const char* v = std::getenv("SS_EDIT_ASCII"); v && *v && std::string(v) != "0")
        look.ascii = true;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if ((a == "--data" || a == "--saves" || a == "--species" || a == "--names-from") && i + 1 >= argc)
            return fail_with(a + " needs a value", 2);
        if (a == "--data")
            data.emplace_back(argv[++i]);
        else if (a == "--saves")
            saves.emplace_back(argv[++i]);
        else if (a == "--species")
            species = argv[++i];
        else if (a == "--names-from")
            names_from = argv[++i];
        else if (a == "--dry-run")
            dry = true;
        else if (a == "--ascii")
            look.ascii = true;
        else if (a.starts_with("--color=") || a.starts_with("--theme=")) {
            const auto eq = a.find('=');
            if (!look_option(look, a.substr(2, eq - 2), a.substr(eq + 1)))
                return fail_with("unknown value in " + a, 2);
        } else if (a == "--help" || a == "-h" || a == "help")
            return std::fputs(usage, stdout), 0;
        else if (a.starts_with("--"))
            return fail_with("unknown option " + a, 2);
        else
            args.push_back(a);
    }
    data = data_dirs(data);
    const std::string command = args.empty() ? "" : args[0];
    std::unique_ptr<save_file> other_game;
    if (!names_from.empty()) {
        auto opened_names = save_file::open(names_from);
        if (!opened_names)
            return fail_with(names_from.string() + ": " + opened_names.error().message, 4);
        other_game = std::move(*opened_names);
        if (other_game->item_names().empty() || other_game->species_names().empty())
            return fail_with(names_from.string() +
                                 ": holds no names (it must be a save the port has written since it began to keep them)",
                             4);
    }

    if (command == "list") {
        for (const auto& f : find_saves(saves, data))
            std::printf("%s\t%s\n", f.path.string().c_str(), f.about.c_str());
        return 0;
    }
    if (command == "presets") {
        for (const auto& p : presets())
            std::printf("%-10s %s%s\n", p.id.c_str(), p.what.c_str(), p.wants_species ? " (needs --species)" : "");
        return 0;
    }
    const bool known = command == "show" || command == "set" || command == "preset" || command == "diff" ||
                       command == "check";
    if (!known) {
        if (args.size() > 1)
            return fail_with("unknown command " + command, 2);
        return run_tui(command, data, saves, look, other_game.get());
    }
    if (args.size() < 2)
        return fail_with(command + " needs a file", 2);
    const fs::path path = args[1];
    auto original = read_file(path);
    if (!original)
        return fail_with(original.error().message, 4);
    auto opened = save_file::parse(*original);
    if (!opened)
        return fail_with(path.string() + ": " + opened.error().message, 4);
    save_file& save = **opened;
    if (other_game) {
        if (other_game->hyperspeed() != save.hyperspeed())
            return fail_with(names_from.string() + " is a save of the other game", 4);
        save.borrow_goal(*other_game);
    }
    const auto n = names::of(save, data, other_game.get());

    if (command == "show") {
        std::string section, group;
        for (auto& f : fields_of(save, n)) {
            if (args.size() > 2 && slug(f.section) != slug(args[2]))
                continue;
            // (Of the bodies, only what is there or could be put there.)
            if (f.where.body >= 0 && (f.where.part == body_part::planet ? f.idle() : f.closed && !f.closed().empty()))
                continue;
            if (f.section == "Expedition" && f.idle && f.idle())
                continue;
            if (f.section != section)
                std::printf("\n== %s\n", (section = f.section).c_str()), group.clear();
            if (f.group != group)
                std::printf("  %s%s\n", (group = f.group).c_str(), f.tag.empty() ? "" : ("  (" + f.tag + ")").c_str());
            std::printf("    %-34s %-22s %s\n", f.label.c_str(), f.show(f.get()).c_str(), f.set ? f.key.c_str() : "");
            // (A species' status is the last of its lines: what it trades follows.)
            if (f.where.species >= 0 && f.where.aspect == 3)
                print_trade(trade_of(save, n, f.where.species));
        }
        return 0;
    }
    if (command == "check") {
        const auto trouble = problems(save);
        for (const auto& line : trouble)
            std::printf("%s\n", line.c_str());
        if (trouble.empty())
            std::puts("nothing odd");
        return trouble.empty() ? 0 : 1;
    }
    if (command == "diff") {
        if (args.size() < 3)
            return fail_with("diff needs two files", 2);
        auto other = save_file::open(args[2]);
        if (!other)
            return fail_with(args[2] + ": " + other.error().message, 4);
        for (const auto& line : differences(save, **other, n))
            std::printf("%s\n", line.c_str());
        return 0;
    }

    if (args.size() < 3)
        return fail_with(command + " needs something to do", 2);
    for (std::size_t i = 2; i < args.size(); ++i) {
        if (command == "preset") {
            int number = 0;
            if (!species.empty()) {
                const auto r = species_named(save, n, species);
                if (!r)
                    return fail_with("no species called " + species, 2);
                number = *r;
            }
            auto said = apply_preset(save, n, args[i], number);
            if (!said)
                return fail_with(said.error().message, 2);
            for (const auto& line : *said)
                std::printf("%s\n", line.c_str());
        } else {
            const auto eq = args[i].find('=');
            if (eq == std::string::npos)
                return fail_with("expected KEY=VALUE, not " + args[i], 2);
            const auto key = args[i].substr(0, eq), text = args[i].substr(eq + 1);
            bool found = false;
            for (auto& f : fields_of(save, n))
                if (f.key == key && f.set) {
                    const auto value = f.read(text);
                    if (!value)
                        return fail_with(key + " does not take " + text, 2);
                    if (const auto why = f.why_not(*value); !why.empty())
                        return fail_with(key + ": " + why, 2);
                    f.set(*value);
                    found = true;
                    break;
                }
            if (!found)
                return fail_with("no field " + key + " (see: ss-edit show FILE)", 2);
        }
    }
    auto before = save_file::parse(*original);
    for (const auto& line : differences(**before, save, n))
        std::printf("%s\n", line.c_str());
    if (save.bytes() == *original) {
        std::puts("nothing to change");
        return 0;
    }
    if (dry)
        return 0;
    auto done = write_save_file(save, path, *original);
    if (!done)
        return fail_with(done.error().message, 3);
    std::printf("written; the old file is %s\n", done->string().c_str());
    return 0;
}
