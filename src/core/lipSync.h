#pragma once

// The hero's mouth moving with the voice (ours; the PS2 version moves a jaw
// bone its models have, by lists of its own for every voice, XA\XANN.PLK).
// The PC models have no jaw: the points of the lower face turn about a hinge
// behind the mouth (where the PS2 models have their jaw bone), as much as the
// voice is loud at the moment heard.

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "skeletonModel.h"

// How open the mouth is along a voice: one value (0 closed .. 1 wide open)
// every step of time, from how loud it is, smoothed (it opens quicker than it
// closes, as a mouth)
struct MouthTrack {
    float step = 0;  // seconds
    std::vector<float> opening;
};

// The track of a voice from its loudness (one value every step seconds, as
// soundLoudness gives it)
MouthTrack mouthTrack(const std::vector<float>& loudness, float step);

// How open the mouth is at a moment of the voice (seconds from its start; a
// little ahead: a mouth opens just before the sound comes out)
float mouthOpening(const MouthTrack& track, float seconds);

// Who says a voice of Dialog\ by its name: 'C' Carnby ("CA_..."), 'A' Aline
// ("AL_..."), 0 someone else or not known
char voiceSpeaker(const std::string& dialogFile);

// The jaw made for a hero's model: its head bone, the hinge (in the model's
// rest place) and the points of the lower face with how much each one goes
// with the jaw (0..1). The PC models' lips share the points of the line
// between them, so the rig parts them: the lower lip's triangles go to copies
// of those points that open with the jaw, and the inside of the mouth fills
// the gap (triangles of a dark place of the face's texture). Empty (no
// points) if the model has no head as the heroes'
struct JawRig {
    int headBone = -1;
    char voice = 0;  // its voice: 'F' high (a woman), 'M' low
    float pitch = 0;  // how high its voice usually is (Hz; 0 not known)
    float hinge[3] = {};
    float widest = 0;  // how far the jaw turns at most (radians)
    // A point that moves when the mouth opens: how much it goes with the jaw
    // (less than 0: the other way, the upper lip rising) and how far it goes
    // toward the middle of the mouth (cm, signed along x: the corners)
    struct Moved {
        uint32_t of;
        float weight;
        float inward;
    };
    std::vector<Moved> points;
    // Points added after the model's own: a copy of a point of the line
    // between the lips, moving that way, at its own place on the texture
    // (the inside of the mouth) or at the point's
    struct Copy {
        uint32_t of;
        float weight;
        float inward;
        bool inside;
    };
    std::vector<Copy> copies;
    float insideU = 0, insideV = 0;
    // The model's materials with the lips parted and the inside of the mouth
    // (and its shadow mesh), to draw the posed points openJaw gives
    SkeletonModel mesh;
};

// The jaw of a model with the face of one of the game's people (the heroes,
// the people of the scenes; not the monsters): empty (headBone -1) if it has
// none
JawRig makeJawRig(const SkeletonModel& model);

// Opens the jaw that much (0..1) in the posed vertices of the model (as
// skinVertices gave them with these bones), adding the rig's copies after
// them: draw them with rig.mesh
void openJaw(const SkeletonModel& model, const JawRig& rig, const std::vector<BoneMatrix>& bones, float opening,
             std::vector<ModelVertex>& posed);
