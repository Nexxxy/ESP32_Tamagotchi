// LUXEL - skeleton (see LUXEL/Skeleton.h).

#include "LUXEL/Skeleton.h"

namespace luxel {

namespace {

// World transform of a bone from its parent (parent-first order assumed).
void chain(const Bone& b, const BoneWorld* out, BoneWorld& w) {
    if (b.parent < 0) {
        w.x = b.x;
        w.y = b.y;
        w.angle = static_cast<int16_t>(b.angle & 255);
        w.grow = b.grow;
        return;
    }
    const BoneWorld& p = out[b.parent];
    fx rx, ry;
    rotateFx(b.x, b.y, p.angle, rx, ry);
    w.x = p.x + rx;
    w.y = p.y + ry;
    w.angle = static_cast<int16_t>((p.angle + b.angle) & 255);
    w.grow = b.grow;
}

}  // namespace

void Skeleton::clear() {
    count_ = 0;
    anchorMask_ = 0;
    anchorsActive_ = true;
}

int Skeleton::addBone(int parent, fx x, fx y, int angle) {
    if (count_ >= kMaxBones) return -1;
    if (parent >= static_cast<int>(count_) || parent < -1) return -1;
    Bone b;
    b.parent = static_cast<int8_t>(parent);
    b.x = static_cast<int16_t>(pvClamp<fx>(x, -32767, 32767));
    b.y = static_cast<int16_t>(pvClamp<fx>(y, -32767, 32767));
    b.angle = static_cast<int16_t>(angle);
    b.grow = 0;
    rest_[count_] = b;
    pose_[count_] = b;
    return count_++;
}

void Skeleton::moveRest(int i, fx dx, fx dy) {
    if (i < 0 || i >= count_) return;
    rest_[i].x = static_cast<int16_t>(pvClamp<fx>(rest_[i].x + dx, -32767, 32767));
    rest_[i].y = static_cast<int16_t>(pvClamp<fx>(rest_[i].y + dy, -32767, 32767));
    pose_[i].x = rest_[i].x;
    pose_[i].y = rest_[i].y;
}

void Skeleton::resetPose() {
    for (int i = 0; i < count_; ++i) pose_[i] = rest_[i];
}

void Skeleton::setAnchored(int i, bool on) {
    if (i < 0 || i >= kMaxBones) return;
    const uint16_t bit = static_cast<uint16_t>(1u << i);
    anchorMask_ = on ? static_cast<uint16_t>(anchorMask_ | bit) : static_cast<uint16_t>(anchorMask_ & ~bit);
}

bool Skeleton::isParentFirst() const {
    for (int i = 0; i < count_; ++i) {
        if (rest_[i].parent >= i || rest_[i].parent < -1) return false;
        if (i > 0 && rest_[i].parent < 0) return false;  // only one root (index 0)
    }
    return true;
}

void Skeleton::evaluate(BoneWorld* out) const {
    if (anchorMask_ == 0 || !anchorsActive_) {
        for (int i = 0; i < count_; ++i) chain(pose_[i], out, out[i]);
        return;
    }
    // With anchoring: compute the rest chain in parallel, anchored bones take it over
    // (bit-identical to the rest pose; grow still comes from the pose).
    BoneWorld rest[kMaxBones];
    for (int i = 0; i < count_; ++i) {
        chain(rest_[i], rest, rest[i]);
        if (isAnchored(i)) {
            out[i] = rest[i];
            out[i].grow = pose_[i].grow;
        } else {
            chain(pose_[i], out, out[i]);
        }
    }
}

void Skeleton::evaluateFirst(BoneWorld* out, int n) const {
    if (n > count_) n = count_;
    for (int i = 0; i < n; ++i) chain(pose_[i], out, out[i]);
}

void Skeleton::evaluateRest(BoneWorld* out) const {
    for (int i = 0; i < count_; ++i) chain(rest_[i], out, out[i]);
}

void Skeleton::toWorld(const BoneWorld& b, fx lx, fx ly, fx& wx, fx& wy) {
    fx rx, ry;
    rotateFx(lx, ly, b.angle, rx, ry);
    wx = b.x + rx;
    wy = b.y + ry;
}

}  // namespace luxel
