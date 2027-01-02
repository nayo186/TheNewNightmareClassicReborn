#include "levelLogic.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>

#include "dataFile.h"
#include "gameTexts.h"

namespace {

constexpr uint32_t kMagic = 0xDEADBEEF, kVersion = 0x0131554C;

// Places in the header of the DRAM block (FUN_0044a39d)
constexpr size_t kLevelScript = 0x14;
constexpr size_t kLeaveLevelScript = 0x18;
constexpr size_t kNoActionScript = 0x1C;
constexpr size_t kTexts = 0x374;             // points to: u32 0, number of texts, list of places
constexpr size_t kPassTriggerCount = 0x390;  // i16
constexpr size_t kZoneTriggerCount = 0x392;  // i16
constexpr size_t kEntryCount = 0x394;        // i16
constexpr size_t kMarkerCount = 0x3A6;       // i16
constexpr size_t kEventCount = 0x3AA;        // i16
constexpr size_t kMarkers = 0x3D8;           // 0x1C bytes each
constexpr size_t kObjects = 0x3BC;           // 0xB4 bytes each
constexpr size_t kObjectSize = 0xB4;
constexpr size_t kActors = 0x3B8;            // 0xD0 bytes each
constexpr size_t kActorSize = 0xD0;
constexpr size_t kEvents = 0x3E0;            // 8 bytes each
// Numbers of the lists of things, in the order of LevelList
constexpr size_t kListCounts[kLevelLists] = { 0x396, 0x398, 0x39A, 0x39C, 0x39E };
constexpr size_t kPassTriggers = 0x3AC;      // 0x10 bytes each
constexpr size_t kZoneTriggers = 0x3B0;      // 0x20 bytes each
constexpr size_t kEntries = 0x3B4;           // 0x24 bytes each
constexpr size_t kCollisionMap = 0x3E4;
constexpr size_t kTriggerMap = 0x3E8;
constexpr size_t kHeaderSize = 0x430;
constexpr size_t kPassTriggerSize = 0x10, kZoneTriggerSize = 0x20, kEntrySize = 0x24;
constexpr int kForcedEntry = 100;
constexpr uint32_t kMaxTexts = 4096;

uint32_t readU32(const uint8_t* p)
{
    uint32_t value;
    std::memcpy(&value, p, 4);
    return value;
}

int16_t readI16(const uint8_t* p)
{
    int16_t value;
    std::memcpy(&value, p, 2);
    return value;
}

float readFloat(const uint8_t* p)
{
    float value;
    std::memcpy(&value, p, 4);
    return value;
}

// A point of the water's surface as the game keeps it (FUN_004189a1): the
// point (+0) turned by a matrix made of quarter turns (+0xC, 3 floats, each
// times pi / 2): about x by the second (FUN_00413b10), then about y by the
// first (FUN_00413bc0), then about z by the third (FUN_00413c70), each turn
// applied to the columns of every row; the point is a row times it
// (FUN_00403d20). Level 144's point 1, (0, 1, 0), takes its height from y
std::array<float, 3> turnedWaterPoint(const uint8_t* p)
{
    float m[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
    // Turns columns a and b of every row: a' = c a - s b, b' = s a + c b
    auto turn = [&m](int a, int b, float angle) {
        const float c = std::cos(angle), s = std::sin(angle);
        for (auto& row : m) {
            const float ra = row[a], rb = row[b];
            row[a] = c * ra - s * rb;
            row[b] = s * ra + c * rb;
        }
    };
    constexpr float kQuarter = 1.5707963705062866f;
    turn(1, 2, readFloat(p + 0x10) * kQuarter);
    turn(2, 0, readFloat(p + 0x0C) * kQuarter);
    turn(0, 1, readFloat(p + 0x14) * kQuarter);
    const float at[3] = { readFloat(p), readFloat(p + 4), readFloat(p + 8) };
    std::array<float, 3> out = {};
    for (int j = 0; j < 3; j++)
        out[size_t(j)] = at[0] * m[0][j] + at[1] * m[1][j] + at[2] * m[2][j];
    return out;
}

// A count of the header (i16), as a size, at most the number of things read
size_t headerCount(const uint8_t* block, size_t at, size_t most)
{
    return std::min(size_t(std::max<int16_t>(readI16(block + at), 0)), most);
}

} // namespace

bool loadLevelLogic(const std::string& dataFolder, int level, const std::string& fileName, LevelLogic& out)
{
    out = LevelLogic{};
    std::vector<uint8_t> data;
    const std::filesystem::path path = std::filesystem::path(dataFolder) / "levels" / std::to_string(level) / fileName;
    if (!readDataFile(path.string(), data) || data.size() < 12 || std::memcmp(data.data(), "DRAM", 4) != 0)
        return false;
    const size_t size = readU32(&data[4]);
    if (size < kHeaderSize || 12 + size > data.size())
        return false;
    out.block.assign(data.begin() + 12, data.begin() + 12 + std::ptrdiff_t(size));
    const uint8_t* block = out.block.data();
    if (readU32(block) != kMagic || readU32(block + 4) != kVersion) {
        out.block.clear();
        return false;
    }

    out.levelScript = readU32(block + kLevelScript);
    out.leaveLevelScript = readU32(block + kLeaveLevelScript);
    out.noActionScript = readU32(block + kNoActionScript);
    const uint32_t map = readU32(block + kCollisionMap);
    out.hasCollision = map != 0 && readCollisionMap(block, size, map, out.collision);

    // The trigger walls and zones, and what each does
    if (readTriggerMap(block, size, readU32(block + kTriggerMap), out.triggers)) {
        const uint32_t passes = readU32(block + kPassTriggers);
        const size_t passCount = headerCount(block, kPassTriggerCount, out.triggers.walls.size());
        if (passes != 0 && passes + kPassTriggerSize * passCount <= size)
            for (size_t k = 0; k < passCount; k++) {
                const uint8_t* p = block + passes + kPassTriggerSize * k;
                out.passTriggers.push_back({ readI16(p + 4), readU32(p + 8), readU32(p + 12) });
            }
        const uint32_t zones = readU32(block + kZoneTriggers);
        const size_t zoneCount = headerCount(block, kZoneTriggerCount, out.triggers.zones.size());
        if (zones != 0 && zones + kZoneTriggerSize * zoneCount <= size)
            for (size_t k = 0; k < zoneCount; k++) {
                const uint8_t* p = block + zones + kZoneTriggerSize * k;
                ZoneTrigger zone{ readU32(p), readU32(p + 4), readU32(p + 8), readU32(p + 12), readI16(p + 0x14), readI16(p + 0x16) };
                zone.useScript = readU32(p + 0x10);
                for (int i = 0; i < 4; i++)
                    zone.items[i] = readI16(p + 0x18 + 2 * size_t(i));
                out.zoneTriggers.push_back(zone);
            }
    }

    // The ways in: position, angles (the one about z is the heading), level
    // one comes from, camera, forced, script
    const uint32_t entries = readU32(block + kEntries);
    const size_t entryCount = std::max<int16_t>(readI16(block + kEntryCount), 0);
    if (entries != 0 && entries + kEntrySize * entryCount <= size)
        for (size_t k = 0; k < entryCount; k++) {
            const uint8_t* p = block + entries + kEntrySize * k;
            LevelEntry entry;
            for (int i = 0; i < 3; i++)
                entry.place[i] = readFloat(p + 4 * size_t(i));
            entry.heading = readFloat(p + 0x14);
            entry.fromLevel = readI16(p + 0x18);
            entry.camera = readI16(p + 0x1A);
            entry.forced = readI16(p + 0x1C) == kForcedEntry;
            entry.script = readU32(p + 0x20);
            out.entries.push_back(entry);
        }

    // The marked places: position, then angles
    const uint32_t markers = readU32(block + kMarkers);
    const size_t markerCount = std::max<int16_t>(readI16(block + kMarkerCount), 0);
    if (markers != 0 && markers + 0x1C * markerCount <= size)
        for (size_t k = 0; k < markerCount; k++) {
            LevelMarker marker;
            for (int i = 0; i < 3; i++) {
                marker.place[i] = readFloat(block + markers + 0x1C * k + 4 * size_t(i));
                marker.angles[i] = readFloat(block + markers + 0x1C * k + 12 + 4 * size_t(i));
            }
            out.markers.push_back(marker);
        }

    // The scripts by number
    const uint32_t events = readU32(block + kEvents);
    const size_t eventCount = std::max<int16_t>(readI16(block + kEventCount), 0);
    if (events != 0 && events + 8 * eventCount <= size)
        for (size_t k = 0; k < eventCount; k++)
            out.events.push_back({ readI16(block + events + 8 * k), readU32(block + events + 8 * k + 4) });

    for (int k = 0; k < kLevelLists; k++)
        out.listSizes[k] = std::max<int16_t>(readI16(block + kListCounts[k]), 0);

    // The things with a model (FUN_0046850c): place, angles, model, animation,
    // flags
    const uint32_t objects = readU32(block + kObjects);
    const size_t objectCount = size_t(out.listSizes[kListObjects]);
    if (objects != 0 && objects + kObjectSize * objectCount <= size)
        for (size_t k = 0; k < objectCount; k++) {
            const uint8_t* p = block + objects + kObjectSize * k;
            LevelObject object;
            for (int i = 0; i < 3; i++) {
                object.place[i] = readFloat(p + 4 * size_t(i));
                object.angles[i] = readFloat(p + 12 + 4 * size_t(i));
            }
            object.model = readI16(p + 0x18);
            object.animation = readI16(p + 0x1C);
            std::memcpy(&object.flags, p + 0x20, 2);
            if (object.flags & 0x01)
                object.memory = readI16(p + 0x1E);
            object.visible = (object.flags & kObjectSeen) != 0;
            object.shadowVisible = (object.flags & kObjectShadowSeen) != 0;
            object.animating = (object.flags & kObjectAnimated) != 0;
            if ((object.flags & 0x80) && (object.flags & kObjectHasModel))
                for (size_t part = 0; part < 4; part++) {
                    object.partSystem[part] = int8_t(p[0x25 + 0x20 * part]);
                    object.partBone[part] = readI16(p + 0x28 + 0x20 * part);
                    object.partLook[part] = int8_t(p[0xA5 + 4 * part]);
                }
            out.objects.push_back(object);
        }

    // The particle systems put somewhere (FUN_0044f5b5)
    const uint32_t things = readU32(block + 0x3C4);
    const size_t thingCount = size_t(out.listSizes[kListThings]);
    if (things != 0 && things + 0x1C * thingCount <= size)
        for (size_t k = 0; k < thingCount; k++) {
            const uint8_t* p = block + things + 0x1C * k;
            LevelThing thing;
            thing.system = int8_t(p[1]);
            std::memcpy(&thing.flags, p + 2, 2);
            for (int i = 0; i < 3; i++) {
                thing.place[i] = readFloat(p + 4 + 4 * size_t(i));
                thing.angles[i] = readFloat(p + 0x10 + 4 * size_t(i));
            }
            out.things.push_back(thing);
        }
    // The characters of the scenes (FUN_00429510): place, angles, model,
    // shown or hidden
    const uint32_t movers = readU32(block + 0x3C0);
    const size_t moverCount = size_t(out.listSizes[kListMovers]);
    if (movers != 0 && movers + 0x40 * moverCount <= size)
        for (size_t k = 0; k < moverCount; k++) {
            const uint8_t* p = block + movers + 0x40 * k;
            LevelMover mover;
            for (int i = 0; i < 3; i++) {
                mover.place[i] = readFloat(p + 4 * size_t(i));
                mover.angles[i] = readFloat(p + 12 + 4 * size_t(i));
            }
            mover.model = readI16(p + 0x18);
            std::memcpy(&mover.flags, p + 0x1C, 2);
            mover.state = (mover.flags & 1) != 0 ? 0 : 5;
            mover.body.x = mover.place[0];
            mover.body.y = mover.place[1];
            mover.body.z = mover.place[2];
            mover.body.heading = mover.angles[2];
            out.movers.push_back(mover);
        }
    // The lights turned on and off, each with its property animation
    // (FUN_0044f99f)
    const uint32_t others = readU32(block + 0x3C8);
    const size_t otherCount = size_t(out.listSizes[kListOthers]);
    if (others != 0 && others + 0x10 * otherCount <= size)
        for (size_t k = 0; k < otherCount; k++) {
            const uint8_t* p = block + others + 0x10 * k;
            LevelOther other;
            other.animation = int8_t(p[1]);
            std::memcpy(&other.flags, p + 2, 2);
            for (int i = 0; i < 3; i++)
                other.place[i] = readFloat(p + 4 + 4 * size_t(i));
            other.on = (other.flags & 1) != 0;
            out.others.push_back(other);
        }
    // The map of ways (its places)
    const uint32_t ways = readU32(block + 0x3D0);
    const size_t wayCount = headerCount(block, 0x3A2, 1024);
    if (ways != 0 && ways + 0x20 * wayCount <= size)
        for (size_t k = 0; k < wayCount; k++) {
            const uint8_t* p = block + ways + 0x20 * k;
            LevelWay way;
            for (int i = 0; i < 3; i++)
                way.place[i] = readFloat(p + 4 * size_t(i));
            const int count = readI16(p + 0x1A);
            const uint32_t list = readU32(p + 0x1C);
            if (count > 0 && list != 0 && list + size_t(count) <= size)
                for (int i = 0; i < count; i++)
                    if (block[list + size_t(i)] < wayCount)
                        way.next.push_back(block[list + size_t(i)]);
            out.ways.push_back(way);
        }
    // The level's lights (FUN_0044fba2)
    const uint32_t lights = readU32(block + 0x3CC);
    const size_t lightCount = headerCount(block, 0x3A0, 256);
    if (lights != 0 && lights + 0x18 * lightCount <= size)
        for (size_t k = 0; k < lightCount; k++) {
            const uint8_t* p = block + lights + 0x18 * k;
            LevelLight light;
            for (int i = 0; i < 3; i++) {
                light.place[i] = readFloat(p + 4 * size_t(i));
                light.colourLit[i] = p[0x0C + i];
                light.colourDark[i] = p[0x10 + i];
            }
            light.fullReach = float(readI16(p + 0x14));
            light.reach = float(readI16(p + 0x16));
            out.lights.push_back(light);
        }

    out.flags = readU32(block + 0x10);
    out.heroModel = size > 0x38E ? readI16(block + 0x38C) : -1;
    for (int i = 0; i < 3; i++) {
        out.ambientLit[i] = block[0x24 + i];
        out.ambientDark[i] = block[0x28 + i];
    }
    out.rainSystem = int8_t(block[0x3F1]);
    out.splashSystem = int8_t(block[0x3F3]);
    out.thrashSystem = int8_t(block[0x3F5]);
    out.ringSystem = int8_t(block[0x3F7]);
    out.bloodSystem = int8_t(block[0x3F9]);
    const int waterCount = readI16(block + 0x3A4);
    const uint32_t water = readU32(block + 0x3D4);
    for (int k = 0; water != 0 && k < waterCount && water + 0x20 * size_t(k) + 0x18 <= size; k++) {
        const uint8_t* p = block + water + 0x20 * size_t(k);
        out.waterPoints.push_back(turnedWaterPoint(p));
    }

    // The slots of the sound bank for the general sounds and the actors'
    for (size_t k = 0; k < out.generalSounds.size(); k++)
        out.generalSounds[k] = readI16(block + 0x34 + 2 * k);
    for (size_t kind = 0; kind < out.actorSounds.size(); kind++)
        for (size_t k = 0; k < out.actorSounds[kind].size(); k++)
            out.actorSounds[kind][k] = readI16(block + 0x74 + 0x30 * kind + 2 * k);

    const int floorKinds = readI16(block + 0x3A8);
    const uint32_t floors = readU32(block + 0x3DC);
    if (floorKinds > 0 && floors != 0 && floors + 0x90 * size_t(floorKinds) <= size)
        for (int k = 0; k < floorKinds; k++) {
            std::array<int16_t, 72> slots;
            for (size_t i = 0; i < slots.size(); i++)
                slots[i] = readI16(block + floors + 0x90 * size_t(k) + 2 * i);
            out.floorSounds.push_back(slots);
        }

    // The actors (FUN_00450c42): model, start state ("npc start state": 0
    // away, 1 here, 2 here with behaviour 2), kind, place, angles
    const uint32_t actors = readU32(block + kActors);
    const size_t actorCount = size_t(out.listSizes[kListActors]);
    if (actors != 0 && actors + kActorSize * actorCount <= size)
        for (size_t k = 0; k < actorCount; k++) {
            const uint8_t* p = block + actors + kActorSize * k;
            LevelActor actor;
            actor.model = readI16(p);
            actor.kind = readI16(p + 8);
            actor.memory = readI16(p + 0xA);
            actor.otherAppear = (uint16_t(readI16(p + 6)) & 4) != 0;
            for (int i = 0; i < 3; i++) {
                actor.place[i] = readFloat(p + 0x18 + 4 * size_t(i));
                actor.angles[i] = readFloat(p + 0x24 + 4 * size_t(i));
            }
            const int start = readI16(p + 4);
            if ((uint16_t(readI16(p + 6)) & 2) != 0 && readI16(p + 0xC) >= 1)
                actor.removeAfter = float(readI16(p + 0xE)) * 100.0f;
            for (int e = 0; e < 24; e++) {
                actor.effectKind[e] = int8_t(p[0xA0 + 2 * e]);
                actor.effectNumber[e] = int8_t(p[0xA1 + 2 * e]);
            }
            // Its places to appear (FUN_00451012), as many as +0x12 says: the
            // game reads them on into the effects if it says 6 (the ARRACHEUR
            // of level 96)
            actor.placeWait = float(readI16(p + 0x10)) * 100.0f;
            const int places = readI16(p + 0x12);
            for (int i = 0; i < places && 0x14 + 0x1C * size_t(i + 1) <= kActorSize; i++) {
                const uint8_t* q = p + 0x14 + 0x1C * size_t(i);
                ActorPlace place;
                place.marks = uint16_t(readI16(q));
                place.reach = readI16(q + 2);
                for (int j = 0; j < 3; j++) {
                    place.place[j] = readFloat(q + 4 + 4 * size_t(j));
                    place.angles[j] = readFloat(q + 0x10 + 4 * size_t(j));
                }
                actor.places.push_back(place);
            }
            if ((actor.kind == 0 || actor.kind == 4 || actor.kind == 9 || actor.kind == 12) && p[0xAE] != 0) {
                actor.deathFlash = int8_t(p[0xAF]);
                actor.deathFlashModel = actor.kind == 9 || actor.kind == 12 ? 6 : 5;
            }
            if (actor.kind == 1 || actor.kind == 7)
                actor.eyeSystem = int8_t(p[0xAF]);
            actor.presence = start == 1 || start == 2 ? ActorPresence::Here : ActorPresence::Away;
            actor.shown = actor.presence == ActorPresence::Here;
            actor.behaviour = start == 2 ? 2 : 1;
            actor.body.x = actor.place[0];
            actor.body.y = actor.place[1];
            actor.body.z = actor.place[2];
            actor.body.heading = actor.angles[2];
            actor.body.centreHeight = kActorCentreHeight;
            out.actors.push_back(actor);
        }

    // The texts: +0x374 points to u32 0, their number and the list of their
    // places, each text ending with a zero
    const uint32_t textList = readU32(block + kTexts);
    const uint32_t textCount = textList != 0 && textList + 12 <= size ? readU32(block + textList + 4) : 0;
    const uint32_t texts = textCount != 0 ? readU32(block + textList + 8) : 0;
    if (textCount <= kMaxTexts && texts != 0 && texts + 4 * size_t(textCount) <= size)
        for (uint32_t k = 0; k < textCount; k++) {
            const uint32_t at = readU32(block + texts + 4 * size_t(k));
            const uint8_t* end = at < size ? static_cast<const uint8_t*>(std::memchr(block + at, 0, size - at)) : nullptr;
            out.texts.push_back(end ? std::string(reinterpret_cast<const char*>(block + at), size_t(end - (block + at)))
                                    : std::string());
        }
    // The edition's own texts (translated ones: Provider\locale)
    localizeTexts(dataFolder, "levels/" + std::to_string(level) + "/" + fileName, out.texts);
    return true;
}

const LevelEntry* chooseEntry(const LevelLogic& logic, int fromLevel)
{
    for (const LevelEntry& entry : logic.entries)
        if (entry.forced)
            return &entry;
    for (const LevelEntry& entry : logic.entries)
        if (fromLevel < 0 ? entry.fromLevel < 0 : entry.fromLevel == fromLevel)
            return &entry;
    return logic.entries.empty() ? nullptr : &logic.entries[0];
}
