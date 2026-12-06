#include "lipSync.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdint>

namespace {

// How far the jaw opens at most (radians)
constexpr float kWidestOpening = 0.13f;  // 7.5 degrees: talking, not shouting
// How much sooner the mouth moves than the sound (seconds)
constexpr float kAhead = 0.04f;
// How quickly the mouth follows (seconds for most of the way): opening and
// closing
constexpr float kOpenTime = 0.03f, kCloseTime = 0.08f;
// How near a point of a model must be to a point of a face's line (squared
// cm: 2.5 mm; the same face in two models may be a millimetre apart)
constexpr float kSamePlace = 0.0625f;
// How far under the line between the lips the lower lip is looked for from
// (cm: a face with few points has its lower lip only just under it)
constexpr float kUnderLine = 0.15f;

// The lower face of each face of the people of the game, measured from its
// head bone's rest place (cm, x right, y ahead, z up): the hinge and the box
// of the points that move (for the heroes, where the PS2 models have their
// jaw bone and its points; for the others, as far from their mouth as the
// heroes'), and the line between the lips, from corner to corner: the
// points of the PC models found there (their lips are one surface, parted
// along it). A model has a face of the table when its line is in one of its
// bones: the heroes and the same heroes in the scenes share theirs. Its
// voice: 'F' high (a woman), 'M' low, and how high it usually is (to tell
// two men or two women apart). How far from its corners the mouth
// opens fully (cm).
// A face whose lips are painted narrower than the line of its mesh (Aline)
// opens softer, as an oval inside them, not as a puppet's slot: the chin
// goes down most in the middle (fully up to softFull cm from it, nothing
// from softNone), the upper lip rises a little (upper: of what the lower one
// goes down), the corners close toward the middle (inward cm), the jaw turns
// less (widest radians) and the inside is the colour of its texture nearest
// to a dark red (insideColour). Zero: as the others
struct LowerFace {
    char voice;
    float pitch;  // its voice's usual pitch (Hz; 0 not known)
    float fall;
    float hinge[3];
    float low[3], high[3];
    float line[12][3];
    int lineCount;
    float softFull, softNone, upper, inward, widest;
    int insideColour[3];
};
const LowerFace kFaces[] = {
    // Carnby
    { 'M', 170.0f, 1.2f, { 0.0f, 0.4f, 5.0f }, { -5.5f, 2.3f, -0.2f }, { 5.7f, 11.2f, 4.1f },
      { { -2.86f, 9.67f, 4.24f }, { -2.46f, 9.81f, 4.21f }, { -2.1f, 10.07f, 4.17f }, { -1.5f, 10.04f, 4.19f },
        { -0.77f, 10.15f, 4.21f }, { 0.0f, 10.26f, 4.23f }, { 0.77f, 10.15f, 4.21f }, { 1.5f, 10.04f, 4.19f },
        { 2.1f, 10.07f, 4.17f }, { 2.46f, 9.81f, 4.21f }, { 2.86f, 9.67f, 4.24f } },
      11 },
    // Aline
    { 'F', 290.0f, 3.0f, { -0.15f, 1.8f, 3.7f }, { -6.3f, 2.9f, -3.0f }, { 5.9f, 12.0f, 2.4f },
      { { 3.01f, 10.6f, 2.74f }, { 1.1f, 11.38f, 2.54f }, { -1.43f, 11.37f, 2.55f }, { -3.32f, 10.61f, 2.74f } },
      4, 0.8f, 5.5f, 0.35f, 1.1f, 0.10f, { 45, 12, 12 } },
    // The old woman with grey hair (level 21: a thing of the level, sitting;
    // her lips painted narrow too)
    { 'F', 245.0f, 3.0f, { -0.14f, 0.28f, 1.94f }, { -5.73f, 2.18f, -3.61f }, { 5.46f, 11.64f, 0.72f },
      { { -2.94f, 8.61f, 0.84f }, { -1.56f, 9.59f, 0.97f }, { -0.13f, 10.14f, 1.17f }, { 1.27f, 9.6f, 0.97f },
        { 2.67f, 8.6f, 0.79f } },
      5, 0.8f, 5.5f, 0.35f, 0.5f, 0.10f, { 45, 12, 12 } },
    // The wounded man with a scar (level 31, a thing of the level)
    { 'M', 115.0f, 1.2f, { -0.32f, 4.05f, -2.36f }, { -5.92f, 5.95f, -7.89f }, { 5.27f, 15.41f, -3.56f },
      { { -3.04f, 12.67f, -3.13f }, { -2.64f, 12.88f, -3.16f }, { -2.02f, 13.26f, -3.24f }, { -1.08f, 13.73f, -3.38f },
        { -0.34f, 13.91f, -3.49f }, { 0.39f, 13.73f, -3.38f }, { 1.34f, 13.26f, -3.24f }, { 1.98f, 12.88f, -3.16f },
        { 2.39f, 12.67f, -3.13f } },
      9 },
    // The man with long hair and a headband (level 104, a character of the
    // scenes)
    { 'M', 0.0f, 1.2f, { 0.0f, 3.26f, 5.19f }, { -5.6f, 5.16f, -0.18f }, { 5.6f, 14.62f, 4.15f },
      { { -2.86f, 11.77f, 4.29f }, { -2.46f, 11.91f, 4.26f }, { -2.1f, 12.16f, 4.22f }, { -1.5f, 12.13f, 4.25f },
        { -0.72f, 13.05f, 4.41f }, { 0.0f, 13.12f, 4.42f }, { 0.72f, 13.05f, 4.41f }, { 1.55f, 12.57f, 4.32f },
        { 2.1f, 12.16f, 4.22f }, { 2.46f, 11.91f, 4.26f }, { 2.86f, 11.77f, 4.29f } },
      11 },
    // The pilot with a cap and a headset (level 144, a thing of the level):
    // his lips are painted in the middle of big triangles, with no points
    // between them, so only his corners: the lower lip and the chin go down
    // and the painted mouth stretches open
    { 'M', 0.0f, 1.2f, { -0.3f, 3.03f, 4.01f }, { -5.89f, 4.93f, -1.16f }, { 5.3f, 14.39f, 3.17f },
      { { -2.45f, 12.89f, 3.24f }, { 1.86f, 12.89f, 3.24f } },
      2 },
    // The old man with white hair (two models)
    { 'M', 125.0f, 1.2f, { -0.2f, 0.93f, 7.37f }, { -5.7f, 1.93f, 1.97f }, { 5.3f, 11.43f, 6.37f },
      { { -3.0f, 9.08f, 6.05f }, { -0.2f, 10.43f, 7.02f }, { 2.6f, 9.08f, 6.05f } },
      3 },
    { 'M', 125.0f, 1.2f, { 0.0f, 1.98f, 6.47f }, { -5.3f, 2.98f, 1.07f }, { 5.33f, 12.48f, 5.47f },
      { { -2.6f, 10.21f, 5.17f }, { 0.01f, 11.48f, 6.06f }, { 2.63f, 10.21f, 5.17f } },
      3 },
    // The man with the eye patch (and the one with glasses, the same face)
    { 'M', 0.0f, 1.2f, { 0.25f, 1.51f, -0.88f }, { -5.35f, 2.51f, -6.28f }, { 5.85f, 12.01f, -1.88f },
      { { -2.65f, 9.76f, -2.12f }, { 0.04f, 11.01f, -1.19f }, { 3.15f, 9.47f, -2.33f } },
      3 },
    { 'M', 0.0f, 1.2f, { 0.09f, 2.5f, -0.83f }, { -5.5f, 3.5f, -6.23f }, { 5.68f, 13.0f, -1.83f },
      { { -2.8f, 10.74f, -2.07f }, { -0.12f, 12.0f, -1.14f }, { 2.98f, 10.45f, -2.28f } },
      3 },
    { 'M', 0.0f, 1.2f, { 0.34f, 2.34f, -0.52f }, { -4.61f, 3.34f, -5.92f }, { 5.28f, 12.84f, -1.52f },
      { { -1.91f, 11.22f, -1.88f }, { -0.57f, 11.84f, -1.42f }, { 0.4f, 11.8f, -1.45f }, { 2.04f, 11.07f, -1.68f },
        { 2.58f, 10.85f, -1.15f } },
      5 },
};

float clamp01(float x)
{
    return std::clamp(x, 0.0f, 1.0f);
}

// A point (or a way, without the move) of the head's rest place carried by
// the head bone in its pose
void carry(const BoneMatrix& m, const float p[3], bool move, float out[3])
{
    for (int i = 0; i < 3; i++)
        out[i] = p[0] * m.m[0][i] + p[1] * m.m[1][i] + p[2] * m.m[2][i] + (move ? m.m[3][i] : 0.0f);
}

} // namespace

MouthTrack mouthTrack(const std::vector<float>& loudness, float step)
{
    MouthTrack track;
    track.step = step;
    if (loudness.empty() || step <= 0)
        return track;
    // Loud for this voice: most of its sound under it (people speak louder
    // or softer)
    std::vector<float> sorted = loudness;
    std::sort(sorted.begin(), sorted.end());
    const float loud = std::max(sorted[size_t(float(sorted.size() - 1) * 0.9f)], 1e-4f);
    const float open = 1.0f - std::exp(-step / kOpenTime), close = 1.0f - std::exp(-step / kCloseTime);
    float now = 0;
    track.opening.reserve(loudness.size());
    for (float l : loudness) {
        // Quiet (breath, noise) is closed
        const float wanted = std::pow(clamp01((l / loud - 0.12f) / 0.88f), 0.7f);
        now += (wanted - now) * (wanted > now ? open : close);
        track.opening.push_back(now);
    }
    return track;
}

float mouthOpening(const MouthTrack& track, float seconds)
{
    if (track.opening.empty() || track.step <= 0 || seconds < 0)
        return 0;
    const float at = (seconds + kAhead) / track.step;
    const size_t k = size_t(at);
    if (k + 1 >= track.opening.size())
        return k < track.opening.size() ? track.opening[k] : 0.0f;
    const float t = at - float(k);
    return track.opening[k] + (track.opening[k + 1] - track.opening[k]) * t;
}

char voiceSpeaker(const std::string& dialogFile)
{
    const size_t slash = dialogFile.find_last_of("/\\");
    const std::string name = dialogFile.substr(slash == std::string::npos ? 0 : slash + 1);
    if (name.size() < 3 || name[2] != '_')
        return 0;
    const char a = char(std::toupper(static_cast<unsigned char>(name[0])));
    const char b = char(std::toupper(static_cast<unsigned char>(name[1])));
    if (a == 'C' && b == 'A')
        return 'C';
    if (a == 'A' && b == 'L')
        return 'A';
    return 0;
}

JawRig makeJawRig(const SkeletonModel& model)
{
    JawRig rig;
    // The face: the one whose line between the lips is in a bone of the
    // model (its head)
    const LowerFace* face = nullptr;
    for (const LowerFace& f : kFaces) {
        for (size_t b = 0; b < model.bones.size() && !face; b++) {
            const ModelBone& bone = model.bones[b];
            if (bone.endVertex - bone.firstVertex < 50 || bone.endVertex > model.vertices.size())
                continue;
            int found = 0;
            for (int n = 0; n < f.lineCount; n++)
                for (uint32_t k = bone.firstVertex; k < bone.endVertex; k++) {
                    const ModelVertex& p = model.vertices[k];
                    const float d[3] = { p.x - bone.rest[0] - f.line[n][0], p.y - bone.rest[1] - f.line[n][1],
                                         p.z - bone.rest[2] - f.line[n][2] };
                    if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] <= kSamePlace) {
                        found++;
                        break;
                    }
                }
            if (found == f.lineCount) {
                face = &f;
                rig.headBone = int(b);
            }
        }
        if (face)
            break;
    }
    if (!face)
        return rig;
    rig.voice = face->voice;
    rig.pitch = face->pitch;
    rig.widest = face->widest > 0 ? face->widest : kWidestOpening;
    const ModelBone& head = model.bones[size_t(rig.headBone)];
    for (int i = 0; i < 3; i++)
        rig.hinge[i] = head.rest[i] + face->hinge[i];
    const uint32_t first = head.firstVertex, end = std::min<uint32_t>(head.endVertex, uint32_t(model.vertices.size()));
    const auto local = [&](uint32_t k, int i) {
        const ModelVertex& p = model.vertices[k];
        return (i == 0 ? p.x : i == 1 ? p.y : p.z) - head.rest[size_t(i)];
    };

    // The line between the lips (every point at its places: a model may
    // have a point twice)
    std::vector<uint8_t> onLine(model.vertices.size()), lower(model.vertices.size());
    float left = 3e38f, right = -3e38f, lineTop = -3e38f, lineBottom = 3e38f;
    for (int n = 0; n < face->lineCount; n++)
        for (uint32_t k = first; k < end; k++) {
            float d = 0;
            for (int i = 0; i < 3; i++)
                d += (local(k, i) - face->line[n][i]) * (local(k, i) - face->line[n][i]);
            if (d > kSamePlace)
                continue;
            onLine[k] = 1;
            left = std::min(left, local(k, 0));
            right = std::max(right, local(k, 0));
            lineTop = std::max(lineTop, local(k, 2));
            lineBottom = std::min(lineBottom, local(k, 2));
        }
    if (left > right)
        return rig;
    const float middle = (left + right) / 2, mouthHalf = (right - left) / 2;
    // The lower lip and the chin under it, between the corners: the points
    // reached from under the mouth without crossing the line
    std::vector<std::vector<uint32_t>> next(model.vertices.size());
    for (const ModelMaterial& material : model.materials)
        for (size_t t = 0; t + 2 < material.triangles.size(); t += 3)
            for (int a = 0; a < 3; a++)
                for (int b = 0; b < 3; b++)
                    if (a != b && material.triangles[t + size_t(a)] < next.size())
                        next[material.triangles[t + size_t(a)]].push_back(material.triangles[t + size_t(b)]);
    const auto between = [&](uint32_t k) {
        return k >= first && k < end && !onLine[k] && std::abs(local(k, 0) - middle) <= mouthHalf + 0.05f
               && local(k, 1) >= face->low[1] && local(k, 2) >= face->low[2] && local(k, 2) <= lineTop + 1.0f;
    };
    std::vector<uint32_t> todo;
    for (uint32_t k = first; k < end; k++)
        if (between(k) && local(k, 2) < lineBottom - kUnderLine) {
            lower[k] = 1;
            todo.push_back(k);
        }
    while (!todo.empty()) {
        const uint32_t k = todo.back();
        todo.pop_back();
        for (uint32_t n : next[k])
            if (n < lower.size() && !lower[n] && between(n)) {
                lower[n] = 1;
                todo.push_back(n);
            }
    }

    // How much each point goes with the jaw: the lower lip fully, less
    // toward the corners (which stay: the mouth opens as a lens); the rest of
    // the box softly at its sides (the upper lip and the cheeks stay)
    const auto lipWeight = [&](uint32_t k) { return clamp01((mouthHalf - std::abs(local(k, 0) - middle)) / face->fall); };
    const float boxMiddle = (face->low[0] + face->high[0]) / 2, halfWidth = (face->high[0] - face->low[0]) / 2;
    const bool soft = face->softNone > face->softFull;
    // The upper lip of a soft face: up to this far over the line (cm)
    constexpr float kUpperLip = 1.8f;
    float lineAhead = 3e38f;
    for (uint32_t k = first; k < end; k++)
        if (onLine[k])
            lineAhead = std::min(lineAhead, local(k, 1));
    // How far a point of the line goes toward the middle (at the corners)
    const auto inwardOf = [&](uint32_t k) {
        const float d = local(k, 0) - middle;
        return std::abs(d) > mouthHalf - 0.3f ? (d > 0 ? -face->inward : face->inward) : 0.0f;
    };
    std::vector<float> weight(model.vertices.size());
    for (uint32_t k = first; k < end; k++) {
        const float x = local(k, 0), y = local(k, 1), z = local(k, 2);
        if (onLine[k]) {
            // The line itself: the upper lip's side (rising) and its corners
            const float w = -face->upper * lipWeight(k), in = inwardOf(k);
            if (w != 0 || in != 0)
                rig.points.push_back({ k, w, in });
            continue;
        }
        if (x >= face->low[0] && x <= face->high[0] && y >= face->low[1] && y <= face->high[1] && z >= face->low[2]
            && z <= face->high[2]) {
            float side;
            if (soft) {
                const float t = clamp01((face->softNone - std::abs(x - middle)) / (face->softNone - face->softFull));
                side = t * t * (3 - 2 * t);
            } else
                side = clamp01((halfWidth - std::abs(x - boxMiddle)) / 1.5f);
            weight[k] = clamp01((face->high[2] - z) / 1.2f) * clamp01((y - face->low[1]) / 2.0f) * side;
        }
        if (lower[k])
            weight[k] = std::max(weight[k], lipWeight(k));
        else if (face->upper > 0 && std::abs(x - middle) <= mouthHalf && y >= lineAhead - 2.0f && z > lineTop - 0.3f
                 && z < lineTop + kUpperLip)
            weight[k] = -face->upper * lipWeight(k) * clamp01((lineTop + kUpperLip - z) / 1.2f);
        if (weight[k] != 0)
            rig.points.push_back({ k, weight[k], 0.0f });
    }

    // The lower lip's triangles: those with a point of it, and those of the
    // line only that touch them along the line
    std::vector<std::vector<uint8_t>> low(model.materials.size());
    const auto edgeKey = [](uint32_t a, uint32_t b) { return (uint64_t(std::min(a, b)) << 32) | std::max(a, b); };
    std::vector<uint64_t> lowerEdges;
    for (size_t m = 0; m < model.materials.size(); m++) {
        const std::vector<uint32_t>& t = model.materials[m].triangles;
        low[m].assign(t.size() / 3, 0);
        for (size_t i = 0; i + 2 < t.size(); i += 3)
            for (int c = 0; c < 3; c++)
                if (t[i + size_t(c)] < lower.size() && lower[t[i + size_t(c)]])
                    low[m][i / 3] = 1;
    }
    for (bool grew = true; grew;) {
        grew = false;
        lowerEdges.clear();
        for (size_t m = 0; m < model.materials.size(); m++)
            for (size_t i = 0; i < low[m].size(); i++)
                if (low[m][i])
                    for (int c = 0; c < 3; c++) {
                        const uint32_t a = model.materials[m].triangles[3 * i + size_t(c)];
                        const uint32_t b = model.materials[m].triangles[3 * i + size_t((c + 1) % 3)];
                        if (a < onLine.size() && b < onLine.size() && onLine[a] && onLine[b])
                            lowerEdges.push_back(edgeKey(a, b));
                    }
        std::sort(lowerEdges.begin(), lowerEdges.end());
        for (size_t m = 0; m < model.materials.size(); m++)
            for (size_t i = 0; i < low[m].size(); i++) {
                const uint32_t* t = &model.materials[m].triangles[3 * i];
                if (low[m][i] || t[0] >= onLine.size() || t[1] >= onLine.size() || t[2] >= onLine.size()
                    || !onLine[t[0]] || !onLine[t[1]] || !onLine[t[2]])
                    continue;
                for (int c = 0; c < 3 && !low[m][i]; c++)
                    if (std::binary_search(lowerEdges.begin(), lowerEdges.end(), edgeKey(t[c], t[(c + 1) % 3]))) {
                        low[m][i] = 1;
                        grew = true;
                    }
            }
    }
    // The edges where the lips part: on the line, of one lower triangle and
    // not of two
    std::vector<uint64_t> parted;
    for (size_t i = 0; i < lowerEdges.size();) {
        size_t j = i;
        while (j < lowerEdges.size() && lowerEdges[j] == lowerEdges[i])
            j++;
        if (j - i == 1)
            parted.push_back(lowerEdges[i]);
        i = j;
    }

    // The copies: for each point of the line, the lower lip's, and the
    // inside of the mouth at the upper lip and at the lower one
    const uint32_t count = uint32_t(model.vertices.size());
    std::vector<uint32_t> lipCopy(model.vertices.size(), UINT32_MAX);
    for (uint32_t k = first; k < end; k++)
        if (onLine[k]) {
            lipCopy[k] = count + uint32_t(rig.copies.size());
            const float w = lipWeight(k), in = inwardOf(k);
            rig.copies.push_back({ k, w, in, false });
            rig.copies.push_back({ k, -face->upper * w, in, true });
            rig.copies.push_back({ k, w, in, true });
        }
    rig.mesh.materials = model.materials;
    rig.mesh.shadow = model.shadow;
    int faceMaterial = -1;
    for (size_t m = 0; m < model.materials.size(); m++)
        for (size_t i = 0; i < low[m].size(); i++)
            if (low[m][i]) {
                if (faceMaterial < 0)
                    faceMaterial = int(m);
                for (int c = 0; c < 3; c++) {
                    uint32_t& p = rig.mesh.materials[m].triangles[3 * i + size_t(c)];
                    if (p < lipCopy.size() && lipCopy[p] != UINT32_MAX)
                        p = lipCopy[p];
                }
            }
    if (faceMaterial < 0)
        return rig;
    ModelMaterial inside = model.materials[size_t(faceMaterial)];
    inside.triangles.clear();
    for (uint64_t e : parted) {
        const uint32_t a = uint32_t(e >> 32), b = uint32_t(e & 0xFFFFFFFFu);
        const uint32_t upperA = lipCopy[a] + 1, upperB = lipCopy[b] + 1, lowerA = lipCopy[a] + 2, lowerB = lipCopy[b] + 2;
        inside.triangles.insert(inside.triangles.end(), { upperA, upperB, lowerB, upperA, lowerB, lowerA });
    }
    rig.mesh.materials.push_back(inside);

    // The inside of the mouth: the darkest place of the face's texture (its
    // texels around dark too, as it is drawn smoothed), or the one nearest
    // to the face's inside colour (its texels around near too)
    if (inside.texture >= 0 && size_t(inside.texture) < model.textures.size()) {
        const ModelTexture& texture = model.textures[size_t(inside.texture)];
        const int size = texture.size;
        const int* colour = face->insideColour;
        const bool coloured = colour[0] + colour[1] + colour[2] > 0;
        int best = INT32_MAX;
        for (int y = 1; y + 1 < size; y++)
            for (int x = 1; x + 1 < size; x++) {
                int brightest = 0;
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++) {
                        const uint32_t c = texture.rgba[size_t(y + dy) * size_t(size) + size_t(x + dx)];
                        const int r = int(c & 0xFF), g = int((c >> 8) & 0xFF), b = int((c >> 16) & 0xFF);
                        const int far = coloured ? (r - colour[0]) * (r - colour[0]) + (g - colour[1]) * (g - colour[1])
                                                       + (b - colour[2]) * (b - colour[2])
                                                 : r + g + b;
                        brightest = std::max(brightest, far);
                    }
                if (brightest < best) {
                    best = brightest;
                    rig.insideU = (float(x) + 0.5f) / float(size);
                    rig.insideV = (float(y) + 0.5f) / float(size);
                }
            }
    }
    return rig;
}

namespace {

// A point of the head at rest turned with the jaw that much, moved that far
// along x (cm) and carried by the head bone in its pose
void turnWithJaw(const SkeletonModel& model, const JawRig& rig, const BoneMatrix& m, uint32_t k, float turn,
                 float across, ModelVertex& out)
{
    const ModelBone& head = model.bones[size_t(rig.headBone)];
    // About the hinge, the chin down: a turn about x (left to right)
    const float a = -rig.widest * turn;
    const float c = std::cos(a), s = std::sin(a);
    const ModelVertex& rest = model.vertices[k];
    const float dy = rest.y - rig.hinge[1], dz = rest.z - rig.hinge[2];
    const float turned[3] = { rest.x + across - head.rest[0], rig.hinge[1] + dy * c - dz * s - head.rest[1],
                              rig.hinge[2] + dy * s + dz * c - head.rest[2] };
    const float normal[3] = { rest.nx, rest.ny * c - rest.nz * s, rest.ny * s + rest.nz * c };
    float place[3], way[3];
    carry(m, turned, true, place);
    carry(m, normal, false, way);
    out.x = place[0];
    out.y = place[1];
    out.z = place[2];
    out.nx = way[0];
    out.ny = way[1];
    out.nz = way[2];
}

} // namespace

void openJaw(const SkeletonModel& model, const JawRig& rig, const std::vector<BoneMatrix>& bones, float opening,
             std::vector<ModelVertex>& posed)
{
    if (rig.headBone < 0 || size_t(rig.headBone) >= bones.size() || posed.size() != model.vertices.size())
        return;
    const BoneMatrix& m = bones[size_t(rig.headBone)];
    for (const JawRig::Moved& point : rig.points)
        if (point.of < posed.size())
            turnWithJaw(model, rig, m, point.of, opening * point.weight, opening * point.inward, posed[point.of]);
    for (const JawRig::Copy& copy : rig.copies) {
        ModelVertex out = posed[copy.of];
        turnWithJaw(model, rig, m, copy.of, opening * copy.weight, opening * copy.inward, out);
        if (copy.inside) {
            out.u = rig.insideU;
            out.v = rig.insideV;
        }
        posed.push_back(out);
    }
}
