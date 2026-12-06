#include "t6club/assets/body_shape.hpp"

#include "t6club/assets/mesh_geometry.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "t6club/base/math.hpp"

namespace T6::assets {

namespace {

// Landmarks as fractions of the standing height, read off the Kenney rig's silhouette.
constexpr float kHipsHeight = 0.47f;
// The heavier the thighs, the higher the hips reach into the waist, so the swell flows into the frame instead of ending at the hip bone.
constexpr float kHipsWrapRise = 0.9f;
constexpr float kHipsWrapGain = 0.08f;
constexpr float kHipsSpread = 0.05f;
// Under the hip bone the feminine swell runs down the outer thigh further the wider it gets, so a broad hip flows into the leg
// instead of overhanging it; the masculine narrowing keeps a fixed reach.
constexpr float kHipsSpreadBelow = 0.05f;
constexpr float kHipsSpreadBelowMasculine = 0.09f;
constexpr float kHipsDrop = 0.7f;
constexpr float kWaistHeight = 0.60f;
constexpr float kWaistSpread = 0.045f;
constexpr float kShoulderHeight = 0.79f;
constexpr float kShoulderSpread = 0.06f;
constexpr float kShoulderReach[2] = {0.22f, 0.46f};
constexpr float kShoulderRoot[2] = {0.05f, 0.18f};
// The waist and ribs pinch the trunk only: beyond it, at the height of the arms, the same bands would drag the arm and the hand inward.
// The hips reach up that far only when the thighs are heavy, and stop where the hand starts.
constexpr float kTrunkReach[2] = {0.11f, 0.19f};
constexpr float kRibsHeight = 0.675f;
constexpr float kRibsSpread = 0.045f;
// The ribcage only ever broadens, with the masculine frame: pinching it too stretched the feminine waist into a long straight cut.
constexpr float kRibsGirth = 0.30f;
constexpr float kRibsDepth = 0.5f;

// A small breast is a teardrop seen from the front: full and round at the underbust fold, tapering into the chest above. Its footprint spans
// kBustBottom..kBustTop, is widest and deepest a little under its middle and fades out at both ends. A big one is a pear lying on the chest.
constexpr float kBustBottom = 0.66f;
constexpr float kBustTop = 0.765f;
constexpr float kBustCenterX = 0.040f;
constexpr float kBustHalfWidth = 0.068f;
constexpr float kBustInnerStretch = 1.4f;
constexpr float kBustPeak = 0.7f;
constexpr float kBustLift = 0.010f;
constexpr float kBustFlare = 0.016f;
constexpr float kBustDepth = 0.090f;
constexpr float kHipsGirthDepth = 0.06f;
constexpr float kWaistGirth = 0.34f;

// The pectoral is a wide plate over the chest: from the sternum, where the pair part, to the front of the arm, with a firm edge underneath.
constexpr float kPectoralCenterX = 0.075f;
constexpr float kPectoralReachX[2] = {0.075f, 0.100f};
constexpr float kPectoralHeight = 0.735f;
constexpr float kPectoralReachUp = 0.055f;
constexpr float kPectoralReachDown = 0.060f;

// The underside of the arm is lifted next to the torso, so the armpit starts higher and the shoulder reads smaller.
constexpr float kArmpitLift = 0.042f;
constexpr float kArmpitReach[4] = {0.095f, 0.125f, 0.16f, 0.21f};

// Limbs are reshaped radially around a centerline measured on the rig's T-pose; hands and the trunk are left alone.
constexpr float kArmGain = 0.30f;
constexpr float kArmFadeIn[2] = {0.13f, 0.27f};
constexpr float kArmFadeOut[2] = {0.30f, 0.345f};
constexpr float kThighAxisX = 0.074f;
constexpr float kThighHeight = 0.345f;
constexpr float kThighSpread = 0.055f;
constexpr float kThighReach = 0.13f;
constexpr float kBulkHeight = 0.40f;
constexpr float kBulkSpreadAbove = 0.05f;
constexpr float kBulkSpreadBelow = 0.12f;
constexpr float kBulkCalfShare = 0.85f;
constexpr float kBulkAnkle[2] = {0.07f, 0.15f};
constexpr float kBulkDepth = 0.5f;
constexpr float kBulkInner = 0.4f;
constexpr float kBulkReach[2] = {0.15f, 0.19f};
constexpr float kFillTop[2] = {0.40f, 0.47f};
constexpr float kFillBottom[2] = {0.06f, 0.13f};
constexpr float kFillInner = 0.5f;

// Each cheek is a broad soft mound low on the back, (1 - rho^2)^fall: nearly a gaussian, so it swells out of the small of the back
// and runs down into the thigh with no edge, and the two meet at the cleft. Its underside reaches further than its top, and further
// still as the thighs take over the growth. The fall stays at least 2 so the mound meets the body without a crease: a sharper edge
// drew an X where the two cheeks meet. Only skin facing backwards is pushed out, so the sides of the hips stay round and the seat never
// turns into a box.
constexpr float kGluteHeight = 0.455f;
constexpr float kGluteCenterX = 0.042f;
constexpr float kGluteWide = 1.1f;
constexpr float kGluteUpper = 1.2f;
constexpr float kGluteLower = 1.4f;
constexpr float kGluteFall = 2.5f;
constexpr float kGluteCleft = 1.9f;
constexpr float kGluteCleftSoftness = 0.012f;
constexpr float kGluteLift = 0.04f;
constexpr float kGluteFlare = 0.34f;
constexpr float kGluteFlareSpread = 0.05f;
constexpr float kGluteFacing = 0.05f;
// Under each cheek runs a shallow fold along the edge of the dome, only on the inner part: from behind it outlines the two cheeks, in profile
// it hardly shows, and the outer part flows on into the thigh.
constexpr float kGluteFoldDepth = 0.22f;
constexpr float kGluteFoldWidth = 0.16f;
constexpr float kGluteFoldReach[2] = {0.9f, 0.8f};
constexpr float kGluteMergeScale = 0.7f;
constexpr float kGluteMergeReach = 0.6f;

// The small of the back dips forward above the cheeks, which is what makes them read as lifted.
constexpr float kArchHeight = 0.55f;
constexpr float kArchSpread = 0.030f;
constexpr float kArchDepth = 0.008f;

float bell(float value, float center, float spread) {
    const float t = (value - center) / spread;
    return std::exp(-0.5f * t * t);
}

float ramp(float value, float full) { return std::clamp(value / full, 0.0f, 1.0f); }

float smooth_step(float edge0, float edge1, float value) {
    const float t = std::clamp((value - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float classic_breast(float x, float y) {
    const float s = (y - kBustBottom) / (kBustTop - kBustBottom);
    if (s <= 0.0f || s >= 1.0f) return 0.0f;

    const float envelope = std::pow(std::sin(base::kPi * std::pow(s, kBustPeak)), 0.85f);
    const float half_width = kBustHalfWidth * std::pow(envelope, 0.9f);
    if (half_width < 1e-4f) return 0.0f;

    const float offset = std::fabs(x) - kBustCenterX;
    const float q = offset / (offset < 0.0f ? half_width * kBustInnerStretch : half_width);
    if (q <= -1.0f || q >= 1.0f) return 0.0f;

    const float round_off = 1.0f - q * q;
    return envelope * round_off * round_off;
}

// The stem end is anchored flush with the skin (zero slope at the top), the body hangs full and low and the underside turns back in
// sharply. Growing it widens and lifts the footprint while the upper slope bulges out from a straight cone into an arc.
float pear_breast(float x, float y, float excess) {
    const float grown = std::min(excess, 2.0f);
    const float center_y = 0.699f - 0.012f * grown;
    const float below = 0.039f * (1.0f + 0.35f * grown);
    const float above = std::min(0.066f * (1.0f + 0.30f * grown), 0.092f);
    const float center_x = kBustCenterX + 0.003f * grown;
    const float half_width = kBustHalfWidth * (1.0f + 0.28f * grown);

    const float offset = std::fabs(x) - center_x;
    const float q = offset / (offset < 0.0f ? half_width * (kBustInnerStretch + 0.25f * grown) : half_width);
    const float w = (y - center_y) / (y < center_y ? below : above);
    const float r2 = q * q + w * w;
    if (r2 >= 1.0f) return 0.0f;

    const float top = smooth_step(0.0f, 1.0f, 0.5f + 0.5f * w / std::max(std::sqrt(r2), 1e-4f));
    const float upper = 1.7f - 0.7f * std::min(excess / 1.5f, 1.0f);
    const float exponent = 0.50f + (upper - 0.50f) * top;
    return std::pow(1.0f - r2, exponent);
}

class Breast {
public:
    explicit Breast(float bust) : growth_(game::growth(bust)), excess_(game::bust_excess(bust)), morph_(smooth_step(0.05f, 0.8f, excess_)) {}

    float dome(float x, float y) const {
        if (growth_ <= 0.0f) return 0.0f;

        const float small = morph_ < 1.0f ? classic_breast(x, y) : 0.0f;
        const float big = morph_ > 0.0f ? pear_breast(x, y, excess_) : 0.0f;
        return small + (big - small) * morph_;
    }

private:
    float growth_;
    float excess_;
    float morph_;
};

float pectoral_dome(float x, float y) {
    const float offset = std::fabs(x) - kPectoralCenterX;
    const float u = offset / kPectoralReachX[offset < 0.0f ? 0 : 1];
    const float v = (y - kPectoralHeight) / (y > kPectoralHeight ? kPectoralReachUp : kPectoralReachDown);
    const float rho = std::hypot(u, v);
    if (rho >= 1.0f) return 0.0f;

    return std::pow(1.0f - rho * rho * rho, 0.7f);
}

class Cheek {
public:
    explicit Cheek(float glutes)
        : growth_(game::growth(glutes)),
          radius_(game::cheek_radius(glutes)),
          center_(kGluteCenterX + 0.004f * std::min(growth_, 3.0f)),
          lower_(kGluteLower + kGluteMergeReach * (1.0f - std::exp(-game::thigh_bulk(glutes) / kGluteMergeScale))) {}

    float dome(float x, float y) const {
        if (growth_ <= 0.0f) return 0.0f;

        const float u = std::hypot(x, kGluteCleftSoftness) - center_;
        const float v = y - kGluteHeight;
        const float reach_x = u < 0.0f ? center_ * kGluteCleft : radius_ * kGluteWide;
        const float reach_y = radius_ * (v > 0.0f ? kGluteUpper : lower_);
        const float rho2 = (u * u) / (reach_x * reach_x) + (v * v) / (reach_y * reach_y);
        if (rho2 >= 1.0f) return 0.0f;

        return std::pow(1.0f - rho2, kGluteFall);
    }

    float fold(float x, float y) const {
        if (growth_ <= 0.0f) return 0.0f;

        const float u = std::hypot(x, kGluteCleftSoftness) - center_;
        const float v = y - kGluteHeight;
        const float reach_x = u < 0.0f ? center_ * kGluteCleft : radius_ * kGluteFoldReach[0];
        const float reach_y = radius_ * kGluteFoldReach[1];
        const float rho = std::hypot(u / reach_x, v / reach_y);
        const float below = 1.0f - smooth_step(-0.2f, 0.3f, v / reach_y);
        const float inner = 1.0f - 0.7f * smooth_step(0.0f, 1.0f, u / reach_x);
        return bell(rho, 1.0f, kGluteFoldWidth) * below * inner;
    }

private:
    float growth_;
    float radius_;
    float center_;
    float lower_;
};

float arm_center_y(float distance) { return 0.743f - 0.105f * (distance - 0.16f); }
float arm_center_z(float distance) { return -0.013f + 0.11f * std::max(0.0f, distance - 0.24f); }

// The trunk is the only thing between the crotch and the arms at these heights, so its depth is the mesh's depth there.
float torso_axis_z(const MeshData& mesh) {
    float lo = 1e9f;
    float hi = -1e9f;
    for (const Vertex& v : mesh.vertices) {
        if (v.position[1] < 0.50f || v.position[1] > 0.62f || std::fabs(v.position[0]) > 0.12f) continue;
        lo = std::min(lo, v.position[2]);
        hi = std::max(hi, v.position[2]);
    }
    return hi > lo ? (lo + hi) * 0.5f : 0.0f;
}

constexpr float kWeightedBust = 1.5f;

// Where the legs meet, the skin follows the pelvis more than either thigh, so a wide stance stretches it into a rounded web instead of a sharp notch.
constexpr float kCrotchHalfWidth = 0.075f;
constexpr float kCrotchBottom = 0.30f;
constexpr float kCrotchTop = 0.43f;
constexpr float kCrotchWeb = 1.0f;
// The seat reaches down the back of the thigh, but only the part over the pelvis sways with it: the thigh swings on its own.
constexpr float kGluteSwayFloor[2] = {0.40f, 0.45f};

// Moves `amount` of a vertex's skinning weight onto `joint`, keeping the four strongest influences.
void add_influence(Vertex& v, int joint, float amount) {
    std::array<std::pair<int, float>, 5> entries{};
    int count = 0;
    for (int k = 0; k < 4; ++k) {
        if (v.weights[k] == 0) continue;
        entries[static_cast<std::size_t>(count++)] = {v.joints[k], static_cast<float>(v.weights[k]) / 255.0f * (1.0f - amount)};
    }
    entries[static_cast<std::size_t>(count++)] = {joint, amount};
    std::sort(entries.begin(), entries.end(), [](const auto& l, const auto& r) { return l.second > r.second; });

    const int kept = std::min(count, 4);
    float total = 0.0f;
    for (int k = 0; k < kept; ++k) total += entries[static_cast<std::size_t>(k)].second;

    v.joints = {};
    v.weights = {};
    int assigned = 0;
    for (int k = 0; k < kept; ++k) {
        v.joints[static_cast<std::size_t>(k)] = static_cast<std::uint8_t>(entries[static_cast<std::size_t>(k)].first);
        v.weights[static_cast<std::size_t>(k)] = static_cast<std::uint8_t>(std::lround(entries[static_cast<std::size_t>(k)].second / total * 255.0f));
        assigned += v.weights[static_cast<std::size_t>(k)];
    }
    v.weights[0] = static_cast<std::uint8_t>(std::clamp(v.weights[0] + (255 - assigned), 0, 255));
}

}

bool add_soft_joints(const MeshData& mesh, game::Skeleton& skeleton) {
    int last_used = 0;
    for (const Vertex& v : mesh.vertices) {
        for (int k = 0; k < 4; ++k) {
            if (v.weights[k] != 0) last_used = std::max(last_used, static_cast<int>(v.joints[k]));
        }
    }
    skeleton.joints.resize(static_cast<std::size_t>(last_used) + 1);
    if (skeleton.joints.size() + 4 > game::kMaxJoints) return false;
    skeleton.finalize();

    const int upper_chest = skeleton.find("UpperChest");
    const int hips = skeleton.find("Hips");
    if (upper_chest < 0 || hips < 0) return false;

    const char* names[4] = {"BustLeft", "BustRight", "GluteLeft", "GluteRight"};
    const int parents[4] = {upper_chest, upper_chest, hips, hips};
    for (int i = 0; i < 4; ++i) skeleton.joints.push_back({names[i], parents[i], {}, base::Mat3::identity()});
    skeleton.finalize();
    return true;
}

void bind_soft_weights(MeshData& mesh, const game::Skeleton& skeleton) {
    const char* names[4] = {"BustLeft", "BustRight", "GluteLeft", "GluteRight"};
    int ids[4];
    for (int i = 0; i < 4; ++i) {
        ids[i] = skeleton.find(names[i]);
        if (ids[i] < 0) return;
    }

    const int hips = skeleton.find("Hips");
    const float axis_z = torso_axis_z(mesh);
    const Breast breast{kWeightedBust};
    const Cheek cheek{kWeightedBust};
    for (Vertex& v : mesh.vertices) {
        const float x = v.position[0];
        const float y = v.position[1];
        const float depth = v.position[2] - axis_z;
        const float left = smooth_step(-0.012f, 0.012f, x);

        const float bust = std::min(1.0f, breast.dome(x, y) * 1.5f) * ramp(depth, 0.04f) * 0.9f;
        const float glute = std::min(1.0f, cheek.dome(x, y) * 1.5f) * ramp(-depth, 0.04f) * smooth_step(kGluteSwayFloor[0], kGluteSwayFloor[1], y) * 0.85f;

        const float amounts[4] = {bust * left, bust * (1.0f - left), glute * left, glute * (1.0f - left)};
        for (int i = 0; i < 4; ++i) {
            if (amounts[i] > 0.02f) add_influence(v, ids[i], amounts[i]);
        }

        const float web = (1.0f - smooth_step(0.0f, kCrotchHalfWidth, std::fabs(x))) * smooth_step(kCrotchBottom, kCrotchTop, y) * (1.0f - smooth_step(kCrotchTop + 0.04f, kCrotchTop + 0.08f, y));
        if (hips >= 0 && web > 0.02f) add_influence(v, hips, kCrotchWeb * web);
    }
}

void remove_thumb(MeshData& mesh, const game::Skeleton& skeleton, const char* first_joint, const char* second_joint) {
    const int first = skeleton.find(first_joint);
    const int second = skeleton.find(second_joint);
    if (first < 0 || second < 0) return;

    const base::Vec3 root = skeleton.bind_position[static_cast<std::size_t>(first)];
    for (Vertex& v : mesh.vertices) {
        int thumb = 0;
        for (int k = 0; k < 4; ++k) {
            if (v.joints[k] == first || v.joints[k] == second) thumb += v.weights[k];
        }
        if (thumb >= 128) v.position = {root.x, root.y, root.z};
    }
}

namespace {

using Position = std::array<float, 3>;

// Everything the traits ask of the mesh, worked out once per player.
struct Build {
    explicit Build(const game::Proportions& traits)
        : breast(traits.bust),
          cheek(traits.glutes),
          glutes(traits.glutes),
          bust_depth(game::bust_projection(traits.bust) * kBustDepth * (1.0f - 0.32f * smooth_step(0.3f, 1.3f, game::bust_excess(traits.bust)))),
          bust_flare(game::bust_projection(traits.bust) * kBustFlare + 0.018f * std::min(game::bust_excess(traits.bust), 2.0f)),
          bust_lift(game::bust_projection(traits.bust) * kBustLift + 0.010f * std::min(game::bust_excess(traits.bust), 2.0f)),
          pectoral_depth(game::pectoral_depth(traits.bust)),
          cheek_depth(game::cheek_depth(traits.glutes)),
          fold_depth(game::cheek_depth(traits.glutes) * kGluteFoldDepth),
          hip_girth(game::hip_flare(traits.silhouette)),
          hip_reach_below(hip_girth < 0.0f ? kHipsSpreadBelowMasculine : kHipsSpreadBelow * (1.0f + kHipsDrop * hip_girth * hip_girth)),
          waist_girth(game::waist_pinch(traits.silhouette) * game::waist_ease(traits.glutes)),
          ribs_girth(std::max(waist_girth, 0.0f)),
          shoulders(game::shoulder_narrowing(traits.silhouette)),
          arm_girth(game::arm_girth(traits.arms)),
          leg_girth(traits.legs),
          leg_fill(game::leg_fill(traits.glutes)),
          thigh_swell(game::thigh_bulk(traits.glutes) * game::kThighBulkGain),
          hip_wrap(1.0f - std::exp(-game::thigh_bulk(traits.glutes) / 0.6f)),
          armpit_height(kArmpitLift * std::min(game::growth(traits.arms) / 0.5f, 1.0f)) {}

    Breast breast;
    Cheek cheek;
    float glutes;
    float bust_depth;
    float bust_flare;
    float bust_lift;
    float pectoral_depth;
    float cheek_depth;
    float fold_depth;
    float hip_girth;
    float hip_reach_below;
    float waist_girth;
    float ribs_girth;
    float shoulders;
    float arm_girth;
    float leg_girth;
    float leg_fill;
    float thigh_swell;
    float hip_wrap;
    float armpit_height;
};

// Frame, bust and seat: bands of the torso that widen or pinch, and the two height fields standing out of the chest and the back.
// Returns how much the vertex was changed, for the normals.
float reshape_trunk(Position& p, const Build& build, float axis_z) {
    const float hips_band = bell(p[1], kHipsHeight, p[1] < kHipsHeight ? build.hip_reach_below : kHipsSpread * (1.0f + kHipsWrapRise * build.hip_wrap));
    const float waist = bell(p[1], kWaistHeight, kWaistSpread);
    const float ribs = bell(p[1], kRibsHeight, kRibsSpread);
    const float trunk = 1.0f - smooth_step(kTrunkReach[0], kTrunkReach[1], std::fabs(p[0]));
    const float hips = hips_band * (1.0f - smooth_step(kArmFadeOut[0], kArmFadeOut[1], std::fabs(p[0])));
    const float girth_width = 1.0f + (build.hip_girth * game::kHipsWidthGain + build.hip_wrap * kHipsWrapGain) * hips + trunk * (build.waist_girth * kWaistGirth * waist + build.ribs_girth * kRibsGirth * ribs);
    const float girth_depth = 1.0f + build.hip_girth * kHipsGirthDepth * hips + trunk * (build.waist_girth * kWaistGirth * waist + build.ribs_girth * kRibsGirth * kRibsDepth * ribs);
    const float lateral = smooth_step(kShoulderRoot[0], kShoulderRoot[1], std::fabs(p[0])) * (1.0f - smooth_step(kShoulderReach[0], kShoulderReach[1], std::fabs(p[0])));
    const float shoulder = bell(p[1], kShoulderHeight, kShoulderSpread) * lateral;

    const float depth = p[2] - axis_z;
    const float behind = ramp(-depth, 0.04f);
    const float bust = build.breast.dome(p[0], p[1]) * ramp(depth, 0.04f);
    const float pectoral = build.pectoral_depth > 0.0f ? pectoral_dome(p[0], p[1]) * ramp(depth, 0.04f) : 0.0f;
    const float glute = build.cheek.dome(p[0], p[1]) * smooth_step(0.0f, kGluteFacing, -depth);
    const float fold = build.cheek.fold(p[0], p[1]) * smooth_step(0.0f, kGluteFacing, -depth);
    const float arch = bell(p[1], kArchHeight, kArchSpread) * behind;
    const float push = build.cheek_depth * glute;
    const float side = p[0] >= 0.0f ? 1.0f : -1.0f;
    const float apart = smooth_step(0.006f, 0.05f, std::fabs(p[0]));

    p[0] = p[0] * girth_width * (1.0f - build.shoulders * shoulder) + side * kGluteFlare * push * apart * bell(p[1], kGluteHeight - 0.005f, kGluteFlareSpread);
    p[1] += kGluteLift * push;
    p[0] += side * build.bust_flare * bust * smooth_step(0.008f, 0.05f, std::fabs(p[0]));
    p[1] += build.bust_lift * bust;
    p[2] = axis_z + depth * girth_depth - push + std::log1p(game::growth(build.glutes)) * kArchDepth * arch + build.bust_depth * bust + build.pectoral_depth * pectoral + build.fold_depth * fold;

    return std::max({hips, waist, ribs * std::min(build.ribs_girth * 4.0f, 1.0f), shoulder * std::fabs(build.shoulders) * 10.0f, bust, pectoral, glute, fold, arch});
}

// The arm is scaled around its own centerline, and the underside next to the torso is lifted so the armpit starts higher.
float reshape_arm(Position& p, const Build& build) {
    const float reach = std::fabs(p[0]);
    const float arm = smooth_step(kArmFadeIn[0], kArmFadeIn[1], reach) * (1.0f - smooth_step(kArmFadeOut[0], kArmFadeOut[1], reach)) * (p[1] > 0.62f ? 1.0f : 0.0f);
    if (arm > 0.0f) {
        const float scale = 1.0f + build.arm_girth * kArmGain * arm;
        const float center_y = arm_center_y(reach);
        const float center_z = arm_center_z(reach);
        p[1] = center_y + (p[1] - center_y) * scale;
        p[2] = center_z + (p[2] - center_z) * scale;
    }
    const float armpit = build.armpit_height * smooth_step(kArmpitReach[0], kArmpitReach[1], reach) * (1.0f - smooth_step(kArmpitReach[2], kArmpitReach[3], reach)) * (1.0f - smooth_step(arm_center_y(reach) - 0.065f, arm_center_y(reach) - 0.015f, p[1])) * (p[1] > 0.60f ? 1.0f : 0.0f);
    p[1] += armpit;
    return arm;
}

// Each thigh is scaled around its own axis: by the leg girth over the mid thigh, and by the swell the glutes hand over past 0.7, fullest at
// the upper thigh and easing down the leg to the calf, mostly on the outside so the two never touch.
float reshape_thigh(Position& p, const Build& build) {
    const float side = p[0] >= 0.0f ? 1.0f : -1.0f;
    const float reach = std::fabs(p[0]);
    const float apart = smooth_step(0.01f, 0.03f, reach);
    const float thigh = bell(p[1], kThighHeight, kThighSpread) * (1.0f - smooth_step(kThighReach - 0.03f, kThighReach, reach)) * apart;
    const float below = kBulkCalfShare + (1.0f - kBulkCalfShare) * bell(p[1], kBulkHeight, kBulkSpreadBelow);
    const float taper = p[1] < kBulkHeight ? below * smooth_step(kBulkAnkle[0], kBulkAnkle[1], p[1]) : bell(p[1], kBulkHeight, kBulkSpreadAbove);
    const float upper_thigh = taper * (1.0f - smooth_step(kBulkReach[0], kBulkReach[1], reach)) * apart;
    const float whole = build.leg_fill > 0.0f ? smooth_step(kFillBottom[0], kFillBottom[1], p[1]) * (1.0f - smooth_step(kFillTop[0], kFillTop[1], p[1])) * (1.0f - smooth_step(kThighReach - 0.03f, kThighReach, reach)) * apart : 0.0f;
    if (thigh > 0.0f || upper_thigh > 0.0f || whole > 0.0f) {
        const float leg_axis = side * kThighAxisX;
        const float girth = build.leg_girth * game::kLegGirthGain * thigh;
        const float swell = build.thigh_swell * upper_thigh;
        const float fill = build.leg_fill * game::kLegGirthGain * whole;
        const float across = p[0] - leg_axis;
        const bool inner = across * side < 0.0f;
        p[0] = leg_axis + across * (1.0f + girth + swell * (inner ? kBulkInner : 1.0f) + fill * (inner ? kFillInner : 1.0f));
        p[2] = -0.005f + (p[2] + 0.005f) * (1.0f + girth + swell * kBulkDepth + fill);
    }
    return std::max({thigh, upper_thigh * std::min(build.thigh_swell * 4.0f, 1.0f), whole * std::min(build.leg_fill * 2.0f, 1.0f)});
}

}

void shape_body(MeshData& mesh, const game::Proportions& proportions) {
    if (proportions == game::Proportions{}) return;

    const Build build{proportions};
    const float axis_z = torso_axis_z(mesh);
    std::vector<float> influence(mesh.vertices.size(), 0.0f);
    for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
        Position& p = mesh.vertices[i].position;
        const float trunk = reshape_trunk(p, build, axis_z);
        const float arm = reshape_arm(p, build);
        influence[i] = std::max({trunk, arm, reshape_thigh(p, build)});
    }

    const WeldedNormals smooth{mesh};
    for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
        if (influence[i] < 0.01f) continue;
        Vertex& v = mesh.vertices[i];
        const Vec target = smooth.at(v.position);
        if (target == Vec{}) continue;

        const float blend = std::min(1.0f, influence[i] * 2.0f);
        for (int axis = 0; axis < 3; ++axis) {
            const float authored = static_cast<float>(v.normal[axis]) / 127.0f;
            v.normal[axis] = static_cast<std::int8_t>(std::lround(std::clamp(authored + (target[axis] - authored) * blend, -1.0f, 1.0f) * 127.0f));
        }
    }
}

}
