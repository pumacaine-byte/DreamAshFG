#pragma once
#include <cmath>

// Linear colour. One key from the upper rear of each fighter and a
// shorter front edge that takes its colour from the closest spell.
namespace AshLight
{
struct RGB { float r,g,b; };
inline constexpr RGB Keys[]={
    {.42f,.59f,1}, {1,.55f,.24f}, {.18f,.77f,1}, {.33f,.51f,1}, {1,.72f,.42f}, {.1f,.82f,1}, {.42f,.59f,1}
};
inline constexpr RGB Accents[]={
    {1,.042f,.109f}, {1,.33f,.032f}, {.041f,.85f,1}, {.67f,.15f,1}, {1,.68f,.17f}, {.12f,.88f,1}, {1,.64f,.3f}
};
inline float Pulse(int tick,int who)
{
    return .5f+.5f*std::sin((tick%240)*.02617993878f+.41f*who);
}
inline float Stroke(int who)
{
    // Follow each fighter's source pixel density.
    constexpr float scale[]={1.15f,.95f,.86f,1.08f,1.06f,.95f,1.1f};
    return scale[who];
}
}

// Scalar part of the pixel shader shared with the portable animation renderer.
// The outer ink remains black. A narrow lit plane sits inside it. A dimmer,
// interrupted second plane catches the flash of nearby attacks.
#define DREAMASH_INK_RULES \
    float keyEdge=saturate((nearBack-farBack)*1.4f); \
    float frontEdge=saturate((nearFace-farFace)*1.24f); \
    float topEdge=saturate((nearTop-farTop)*1.19f); \
    float ink=saturate((alpha-.27f)*1.9f); \
    float shade=saturate(.91f-.61f*v); \
    float band=abs(v+u*.34f-(.19f+.81f*wave)); \
    float sheen=saturate(1.f-band*26.f)+.5f*saturate(1.f-abs(band-.053f)*110.f); \
    float faceLit=saturate(1.f-2.7f*abs(v-sourceY)); \
    float rimScale=(.26f+.62f*shade+.32f*sheen)*ink; \
    float backLight=rimScale*(keyEdge*.48f+topEdge*.38f); \
    float flare=(.11f+power*(.35f+faceLit))*(frontEdge+.18f*topEdge)*ink; \
    float gloss=ink*sheen*saturate((value-.36f)*3.5f)*.068f;
#define DREAMASH_TOSTR_INNER(...) #__VA_ARGS__
#define DREAMASH_TOSTR(...) DREAMASH_TOSTR_INNER(__VA_ARGS__)

