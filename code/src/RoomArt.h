#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "Room.h"

// Lighting is rebuilt from the live tiles, so collecting an orb, breaking the
// seal or scrolling the camera never leaves a glow in the wrong place.
namespace art {
struct Palette {
    int air, rock, edge, mineral, spark;
    short stone256, metal256, detail256;
};

inline int area(const Room& room) {
    for (int n = 1; n <= 5; ++n)
        if (room.id() == "room" + std::to_string(n)) return n - 1;
    return 0;
}

constexpr Palette palettes[] = {
    // air      rock      edge      mineral   spark     indexed wall, metal, detail
    {0x092128, 0x22515b, 0x65ac9e, 0x49efd2, 0xc5ff75,  30, 116,  36}, // Sump
    {0x291715, 0x71412d, 0xe99c53, 0x70d7fa, 0xffb54e, 130, 215, 137}, // Mine
    {0x121332, 0x3c417c, 0x99a3e9, 0x50dfee, 0x75ffc4,  61, 153,  62}, // Temple
    {0x280d1b, 0x722638, 0xe97360, 0xffae53, 0xff794d, 124, 209, 131}, // Hollow
    {0x200f33, 0x593875, 0xc18aef, 0xffabce, 0xffda91,  97, 183, 134}, // Mouth
};

inline int mix(int a, int b, float t) {
    t = std::clamp(t, 0.f, 1.f);
    int out = 0;
    for (int shift : {0, 8, 16}) {
        int x = (a >> shift) & 255, y = (b >> shift) & 255;
        out |= static_cast<int>(x + (y - x) * t + .5f) << shift;
    }
    return out;
}

inline unsigned noise(int x, int y) {
    std::uint32_t n = (x * 0x9e3779b9u) ^ (y * 0x85ebca6bu);
    n = (n ^ (n >> 16)) * 0x7feb352du;
    return n ^ (n >> 15);
}

struct Light {
    int tint = 0;
    float power = 0;
};
struct Ink { int fg, bg; };

class Lighting {
public:
    Lighting(const Room& room, int playerX, int playerY)
        : width_(room.width()), height_(room.height()), field_(width_ * height_),
          zone(area(room)), p(palettes[zone]) {
        for (int y = 0; y < height_; ++y) {
            for (int x = 0; x < width_; ++x) {
                switch (room.at(x, y)) {
                    case tiles::Checkpoint: lamp(x,y,9,0xffbd4f,.94f); break;
                    case tiles::Crystal:    lamp(x,y,7,p.mineral,.76f); break;
                    case tiles::Fungus:     lamp(x,y,4,p.spark,.36f); break;
                    case tiles::Water:      lamp(x,y,5,0x308cf4,.6f); break;
                    case tiles::Veil:       lamp(x,y,5,0xc15aff,.78f); break;
                    case tiles::Seal:       lamp(x,y,8,0xff4435,.94f); break;
                    case tiles::Spike:      lamp(x,y,4,0xff4633,.53f); break;
                    case tiles::Heart:      lamp(x,y,6,0xff527a,.85f); break;
                    case tiles::DashOrb:    lamp(x,y,8,0x48e9ff,.9f); break;
                    case tiles::JumpOrb:    lamp(x,y,8,0xffdb5a,.95f); break;
                    case tiles::Exit:       lamp(x,y,12,0xffcc89,.9f); break;
                    default: break;
                }
            }
        }
        if (room.inside(playerX,playerY)) lamp(playerX,playerY,8,0xb5dcff,.85f);
    }

    Light at(int x, int y) const { return field_[y * width_ + x]; }

    static float exposureAt(int x, int y) {
        return .54f + .27f * waveAt(x, y) + speckleAt(x, y);
    }

    Ink paint(char tile, int x, int y, bool ledge, bool motif) const {
        const auto light = at(x,y);
        const float glow = light.power;
        // Broad pools of local colour. Noise is fixed to the map, never to the camera.
        const float wave = waveAt(x, y);
        const float fleck = speckleAt(x, y);
        const float exposure = exposureAt(x, y);
        int air = mix(0x000001,p.air,exposure);
        if (zone == 4 && y < 9 && x > 17)
            air = mix(air,0xffb075,(9-y)*.019f*(1 + std::sin(.54f*x + .27f*y)));
        const int bg = mix(air,light.tint,.25f*glow);
        const int stone = mix(mix(p.rock,p.edge,.24f + .1f*wave + fleck),light.tint,.82f*glow);
        const int metal = mix(p.edge,0xfff6db,.24f);
        switch (tile) {
            case tiles::Wall: {
                const int shade = mix(p.rock,stone,.66f);
                int wall = mix(0x040410,shade,.74f + .11f*wave + .4f*glow);
                if (ledge) wall = mix(wall,p.edge,.30f);
                // Tinted line over a dark bed. Lit edges and footholds read brighter.
                int line = mix(wall, p.edge, ledge ? .68f : .43f);
                return {mix(line, light.tint, .70f * glow), mix(0x030307, wall, .36f)};
            }
            case tiles::Machine: return {metal,mix(p.rock,stone,.36f)};
            case tiles::Bridge:  return {metal,mix(p.rock,stone,.24f)};
            case tiles::Column:  return {mix(p.rock,p.edge,.44f),bg};
            case tiles::Debris:  return {mix(p.edge,p.spark,.25f),bg};
            case tiles::Fungus:  return {p.spark,bg};
            case tiles::Crystal: return {p.mineral,bg};
            case tiles::Water:   return {0x65dfff,0x123d80};
            case tiles::Door:    return {0xffc367,bg};
            case tiles::Spike:   return {0xff8667,0x600f22};
            case tiles::Veil:    return {0xffb6ff,0x57258c};
            case tiles::Seal:    return {0xff9962,0x951432};
            case tiles::Exit:    return {0xfff2cf,mix(0xb57658,0xfcbb74,.48f+.42f*std::sin(x*.35f))};
            case tiles::Checkpoint: return {0x2c1506,0xffcf64};
            case tiles::DashOrb:    return {0x0a1935,0x71edff};
            case tiles::JumpOrb:    return {0x392107,0xffed84};
            case tiles::Heart:      return {0xff7998,bg};
            default: {
                const int tint = mix(p.edge,light.tint,glow);
                return {mix(bg,tint,motif ? .47f : .13f+fleck+.37f*glow),bg};
            }
        }
    }

private:
    static float waveAt(int x, int y) {
        return std::sin(.27f*x + .36f*y) + std::sin(.53f*y - .15f*x);
    }
    static float speckleAt(int x, int y) { return (noise(x,y) % 17) / 100.f; }

    void lamp(int cx, int cy, int radius, int tint, float power) {
        // Terminal cells are roughly twice as tall as they are wide.
        for (int y = std::max(0,cy-radius/2); y <= std::min(height_-1,cy+radius/2); ++y)
            for (int x = std::max(0,cx-radius); x <= std::min(width_-1,cx+radius); ++x) {
                float d2 = (x-cx)*(x-cx) + 4*(y-cy)*(y-cy);
                float falloff = std::max(0.f,1.f-d2/(radius*radius));
                float value = power*falloff*falloff;
                auto& l = field_[y*width_+x];
                if (value > l.power) l = {tint,value};
            }
    }
    int width_, height_;
    std::vector<Light> field_;
public:
    const int zone;
    const Palette& p;
};
} // namespace art
