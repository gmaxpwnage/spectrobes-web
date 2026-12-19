#pragma once

#include "ground.hpp"
#include "transition.hpp"

namespace spectrobes::map {

// 020A7400. Most battle stages depend on the planet and area bytes.
// Two areas use individual rooms, including holes in their numbering.
constexpr uint16_t battleGroup(uint16_t map) {
    switch (map >> 8) {
    case 0x12:
        return 1;
    case 0x22:
        return 2;
    case 0x23:
        return map == 0x2300 ? 2 : (map == 0x2308 || map == 0x2310 || map == 0x2318 ? 3 : 0);
    case 0x24:
        return 4;
    case 0x31:
    case 0x32:
        return 5;
    case 0x33:
    case 0x34:
        return 6;
    case 0x41:
        return 7;
    case 0x42:
    case 0x43:
        return 8;
    case 0x51:
        return 9;
    case 0x52:
    case 0x53:
        return 10;
    case 0x61:
        return map == 0x6100 ? 11 : (map == 0x6108 || map == 0x6110 || map == 0x6118 ? 12 : 0);
    case 0x62:
        return 12;
    case 0x71:
        return 14;
    case 0x72:
        return 15;
    case 0x73:
        return 16;
    default:
        return 0;
    }
}

struct EncounterSymbol {
    struct Rules {
        uint8_t behavior = 0, pace = 0, roaming = 0, pursuit = 0;
        std::array<uint16_t, 8> choices{};
        std::array<std::array<uint16_t, 3>, 16> groups{};
    };
    enum class Goal { none, player, waypoint };
    Goal goal = Goal::none;
    unsigned index = 0;
    Vector3 position{}, safe{}, waypoint{}, model{}, ring{};
    int speed = 0, cooldown = 0, distance = 0, height = 0;
    int offsetY = 0, offsetZ = 0;
    uint16_t pitch = 0, spin = 0;
    int16_t opacity = 0;
    bool pursuing = false, visible = false, drawn = false, previousVisible = false;

    // 020A7C8C and 020A82B8. Ignore the supplied Y even on restore.
    // The first cast starts at zero. The downward retry reuses the
    // coordinate buffer from the preceding query.
    void initialize(unsigned slot, Vector3 start, const Ground& ground, const Field& field) {
        *this = {};
        index = slot;
        position = {start.x, 0, start.z};
        int depth = 0;
        if (auto hit = ground.probe(position, true)) {
            depth = hit->coordinates.y;
            position.y = depth + 1024;
        }
        if (!ground.probe(position, false, &depth)) position.y += 1024 - depth;
        ring = position;
        distance = separation(position, field.position);
        opacity = distance <= 102400 ? 31 : 0;
    }

    // 020A72C4 and 020A80D0. Type 4 only rerolls the first empty
    // slot. A later zero ends its lineup. Groups replace all slots.
    template <class Host>
    bool choose(const Rules& rules, Save& save, Host& host) const {
        if (std::all_of(rules.choices.begin(), rules.choices.end(), [](auto n) { return !n; }))
            return false;
        Encounter result;
        for (unsigned i = 0; i < result.slots.size(); ++i) {
            auto& slot = result.slots[i];
            unsigned attempts = 0;
            do {
                if (++attempts > 4096) return false;
                auto pick = host.random(8);
                if (pick >= rules.choices.size()) return false;
                slot = rules.choices[pick];
            } while (!slot && (!i || rules.behavior != 4));
            if (!slot) break;
            if (slot >= 100) {
                const unsigned group = slot - 100;
                if (group >= rules.groups.size()) return false;
                result.slots = rules.groups[group];
                break;
            }
        }
        result.group = battleGroup(save.location.flags);
        result.mode = 4;
        if (rules.behavior == 4) result.variant = rules.pace;
        save.encounter = result;
        return true;
    }

    // 020393FC. Hardware square root is floored before the last shift.
    static int separation(Vector3 a, Vector3 b) {
        Vector3 d{a.x - b.x, a.y - b.y, a.z - b.z};
        const uint64_t square = uint64_t(vectorDot(d, d)) * 4;
        auto root = uint64_t(std::sqrt(double(square)));
        if (root > UINT32_MAX || root * root > square) --root;
        return int((root + 1) / 2);
    }

    // 020A70B4 and 020A7F58. Type 4 stays at its initial coordinates
    // and starts request 20 without writing back a roaming position.
    template <class Host>
    bool tick(const Rules& rules, Save& save, Field& field, Host& host,
              const Ground* floorMesh = nullptr) {
        if (field.request != Exit::idle) return true;
        previousVisible = visible;
        const bool special = rules.behavior == 4;
        if (!special && !move(rules, field, host, floorMesh)) return false;
        model = ring = position;
        model.y += offsetY + (height >> 2);
        model.z += offsetZ;
        ring.y += offsetY;
        ring.z += offsetZ;
        pitch = 65535 - 182 * host.pitchDegrees();
        spin -= 736;
        distance = separation(position, field.position);
        visible = true;
        if (distance >= 102400) {
            if (opacity > 1)
                --opacity;
            else
                visible = drawn = false;
        } else {
            if (opacity < 31) ++opacity;
            drawn = true;
        }
        if (special ? distance <= 16384
                    : distance <= 8192 && std::abs(field.position.y - position.y) <= 4096) {
            if (!choose(rules, save, host)) return false;
            field.request = special ? Exit::battleVariant : Exit::battle;
            host.battleMusic(41);
        }
        if (special) return true;
        host.remember(index, position);
        if (index < save.symbols.size()) save.symbols[index].position = position;
        return true;
    }

private:
    // 020A7A84. Losing pursuit leaves the existing goal intact.
    void detect(unsigned kind, const Field& field) {
        if (kind == 0 || kind == 4)
            pursuing = false;
        else if (kind <= 3) {
            if (separation(position, field.position) > int(kind + 1) * 8192)
                pursuing = false;
            else if (!cooldown) {
                pursuing = true;
                goal = Goal::player;
            }
        }
        if (cooldown > 0) --cooldown;
    }

    // 020A7648 dispatches through the three handlers at 020D43AC.
    template <class Host>
    bool move(const Rules& rules, const Field& field, Host& host, const Ground* floorMesh) {
        if (rules.behavior == 1) {
            pursuing = false;
            goal = Goal::none;
            host.offsets(position, offsetY, offsetZ);
            return true;
        }
        if (rules.behavior > 2) return false;
        if (rules.behavior == 0 && goal == Goal::none) {
            constexpr int speeds[] = {168, 252, 420, 504, 0};
            speed = rules.pace < 5 ? speeds[rules.pace] : 0;
            if (!pursuing) {
                if (!rules.roaming)
                    goal = Goal::player;
                else if (rules.roaming < 4) {
                    const auto radius = int(host.random(4 + 4 * rules.roaming));
                    auto angle = host.random(65535) >> 4;
                    waypoint.x = position.x + radius * host.sine(angle);
                    waypoint.z = position.z + radius * host.cosine(angle);
                    goal = Goal::waypoint;
                }
            }
        }
        detect(rules.pursuit, field);
        if (rules.behavior == 0 && field.scripted) return true;
        if (goal != Goal::none) {
            const auto& target = goal == Goal::player ? field.position : waypoint;
            Vector3 delta{target.x - position.x, 0, target.z - position.z};
            if (!pursuing && separation(delta, {}) <= 8192) {
                goal = Goal::none;
                return true;
            }
            const auto step = normalizedVector(delta);
            position.x += fixedProduct(step.x, speed);
            position.z += fixedProduct(step.z, speed);
        }
        if ((index ^ host.frame()) & 1) return true;
        if (speed > 0) {
            std::optional<int> ground;
            if (floorMesh) {
                if (auto hit = floorMesh->probe(position)) ground = hit->coordinates.y;
            } else
                ground = host.floor(position);
            if (ground) {
                position.y += 1024 - *ground;
                safe = position;
            } else {
                position = safe;
                goal = Goal::none;
                cooldown = 30;
                pursuing = false;
            }
        }
        host.offsets(position, offsetY, offsetZ);
        return true;
    }
};

// 0209B86C and 0209C1E8. The room header selects the ground variant
// and indicates whether the second inner file contains encounter rules.
struct RoomEncounters {
    struct Spawn {
        int16_t x = 0, z = 0;
        EncounterSymbol::Rules rules;
    };
    uint16_t limit = 0, groundVariant = 0;
    std::vector<Spawn> spawns;

    struct Placement {
        Vector3 position;
        unsigned slot;
        bool special;
    };

    // 02099110. The random definition supplies coordinates, while the
    // object receives the sequential slot. Close draws consume a slot
    // without marking that definition used. Type 4 has its own pass.
    template <class Host>
    std::optional<std::vector<Placement>> place(Save& save, const Field& field, Host& host) const {
        if (spawns.size() > 16 || save.transition > save.symbols.size()) return {};
        std::vector<Placement> result;
        const bool special = std::any_of(spawns.begin(), spawns.end(),
                                         [](const Spawn& s) { return s.rules.behavior == 4; });
        const unsigned count =
            save.transition ? save.transition : std::min<size_t>(limit, spawns.size());
        auto point = [&](const Spawn& s) -> Vector3 {
            return {s.x * 4096, field.position.y, s.z * 4096};
        };
        if (!special || count != 1) {
            if (save.transition) {
                for (unsigned i = 0; i < count; ++i)
                    result.push_back({save.symbols[i].position, i, false});
            } else {
                std::array<bool, 16> used{};
                // Bound retries for invalid rooms or a stalled random source.
                unsigned attempts = 0;
                for (unsigned i = 0; i < count;) {
                    if (++attempts > 4096) return {};
                    const unsigned j = host.random(unsigned(spawns.size()));
                    if (j >= spawns.size()) return {};
                    if (used[j]) continue;
                    const auto p = point(spawns[j]);
                    if (EncounterSymbol::separation(p, field.position) <= 40960) {
                        ++i;
                        continue;
                    }
                    if (spawns[j].rules.behavior == 4) continue;
                    result.push_back({p, i++, false});
                    used[j] = true;
                }
            }
        }
        for (unsigned i = 0; i < spawns.size(); ++i) {
            if (spawns[i].rules.behavior != 4) continue;
            const auto p = point(spawns[i]);
            if (EncounterSymbol::separation(p, field.position) >= 16794) result.push_back({p, i, true});
        }
        save.transition = uint16_t(count);
        for (auto& s : save.symbols) {
            s.position.x = s.position.z = 0;
            s.index = -1;
        }
        return result;
    }

    static std::optional<RoomEncounters> load(Bytes file, unsigned roomEntry) {
        if (roomEntry < 4) return {};
        auto unpacked = unpackLz10(fieldEntry(file, roomEntry));
        if (!unpacked) return {};
        Bytes directory{unpacked->data(), unpacked->size()};
        return decode(directory);
    }

    static std::optional<RoomEncounters> decode(Bytes directory) {
        auto header = fieldEntry(directory, 1);
        if (header.size != 56) return {};
        RoomEncounters room;
        room.groundVariant = header.half(52);
        if (!(header.half(42) & 16)) return room;
        const auto data = fieldEntry(directory, 2);
        room.limit = data.half(0);
        const unsigned count = data.half(2), groups = data.half(4), lists = data.half(6);
        if (count > 16 || groups > 16 || lists != count ||
            !data.contains(0, 8 + 8 * count + 6 * groups + 16 * lists))
            return {};
        room.spawns.resize(count);
        const auto groupStart = 8 + 8 * count;
        const auto listStart = groupStart + 6 * groups;
        for (unsigned i = 0; i < count; ++i) {
            auto& spawn = room.spawns[i];
            const auto record = data.slice(8 + i * 8, 8);
            spawn.x = int16_t(record.half(0));
            spawn.z = int16_t(record.half(2));
            auto& rules = spawn.rules;
            rules.behavior = record.data[4];
            rules.pace = record.data[5];
            rules.roaming = record.data[6];
            rules.pursuit = record.data[7];
            for (unsigned j = 0; j < groups; ++j)
                for (unsigned k = 0; k < 3; ++k)
                    rules.groups[j][k] = data.half(groupStart + 6 * j + 2 * k);
            for (unsigned j = 0; j < 8; ++j) rules.choices[j] = data.half(listStart + 16 * i + 2 * j);
        }
        return room;
    }
};

} // namespace spectrobes::map
