#include "src/gfx/scene.h"

#include <cstring>

#include "src/gfx/font.h"

namespace gfx {

void Scene::reset() {
    count_ = 0;
    textUsed_ = 0;
    errors_ = 0;
}

Element* Scene::next() {
    if (count_ >= kMaxElements) {
        ++errors_;
        return nullptr;
    }
    return &elements_[count_++];
}

bool Scene::addSprite(const Sprite2d& s) {
    Element* e = next();
    if (!e) return false;
    e->op = Op::Sprite;
    e->sprite = s;
    return true;
}

bool Scene::addAnim(const Anim2d& a) {
    Element* e = next();
    if (!e) return false;
    e->op = Op::Anim;
    e->sprite = Sprite2d{a.pos, a.sprite};
    return true;
}

bool Scene::addBox(const Box2d& b) {
    Element* e = next();
    if (!e) return false;
    e->op = Op::Box;
    e->box = b;
    return true;
}

bool Scene::addText(const Text2d& t) {
    Element* e = next();
    if (!e) return false;
    size_t len = t.text ? std::strlen(t.text) : 0;
    const size_t room = kTextArenaBytes - textUsed_;
    if (len > room) {
        len = room;
        ++errors_;
    }
    // A cut may split a UTF-8 sequence; the decoder shows a '?' for a truncated tail.
    if (len) std::memcpy(arena_ + textUsed_, t.text, len);
    TextEl& te = e->text;
    e->op = Op::Text;
    te.pos = t.pos;
    te.offset = static_cast<uint16_t>(textUsed_);
    te.length = static_cast<uint16_t>(len);
    te.glyphs = static_cast<uint16_t>(countGlyphs(arena_ + textUsed_, len));
    te.size = t.size ? t.size : 1;
    te.color = t.color;
    te.bg = t.bg;
    textUsed_ += len;
    return true;
}

bool Scene::addBar(const Bar2d& b) {
    Element* e = next();
    if (!e) return false;
    e->op = Op::Bar;
    e->bar = b;
    return true;
}

}  // namespace gfx
