#pragma once

// Who says each voice of the scenes (cs\, radio\), for our lip sync. The PC
// scenes do not say it; the same scenes of the PlayStation 2 version do
// (their orders 55/58, 56/59 and 57/60 open and close a mouth). Our table
// keeps only that (tools/makeSceneSpeakers.py, sceneSpeakers.inc): which
// face, never anything of the game's files.

#include <string>

// The speaker number of the level's thing 0 (a person the level shows as a
// thing: the old woman in her bed...); a character of the scene k is 1 + k,
// the hero 0, nobody seen -1
constexpr int kSceneThingSpeaker = 1000;
// A voice of a scene the table does not have
constexpr int kSpeakerNotKnown = -2;

// Who says a voice of a scene ("cs\c201_008", "radio\98": any case, with or
// without a slash before), or kSpeakerNotKnown
int sceneVoiceSpeaker(const std::string& scene, int voice);
