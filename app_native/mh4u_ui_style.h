// Shared style foundation for Modern Tweaks. Original vector artwork, inspired
// by the game's wood, parchment, ochre trim and angular ornaments. No texture
// pack dependency. Replace these procedural surfaces with original-game assets
// when the asset loader is ready.
#pragma once
#include "imgui.h"
namespace Mh4uUi {
inline constexpr ImU32 Wood = IM_COL32(48, 29, 17, 225);
inline constexpr ImU32 Dark = IM_COL32(22, 16, 11, 235);
inline constexpr ImU32 Parchment = IM_COL32(230, 215, 164, 255);
inline constexpr ImU32 Ochre = IM_COL32(166, 125, 53, 255);
inline constexpr ImU32 Gold = IM_COL32(255, 213, 95, 255);
inline constexpr ImU32 Orange = IM_COL32(231, 141, 37, 255);
inline constexpr ImU32 Shadow = IM_COL32(12, 9, 5, 245);
inline constexpr ImU32 Muted = IM_COL32(130, 120, 92, 255);
inline constexpr ImU32 Ink = IM_COL32(44, 30, 16, 255);
inline void Diamond(ImDrawList* dl, ImVec2 c, float r, ImU32 color) {
    const ImVec2 points[] = {{c.x,c.y-r},{c.x+r,c.y},{c.x,c.y+r},{c.x-r,c.y}};
    dl->AddConvexPolyFilled(points, 4, color);
}
inline void Polygon(ImDrawList* dl, const ImVec2* p, int n, ImU32 fill, ImU32 edge, float w) {
    dl->AddConvexPolyFilled(p,n,fill);
    for (int i=0;i<n;++i) dl->AddLine(p[i],p[(i+1)%n],edge,w);
}
inline void CenterText(ImDrawList* dl, ImVec2 c, float size, ImU32 color, const char* text) {
    ImFont* font=ImGui::GetFont();
    const ImVec2 ts=font->CalcTextSizeA(size, 1e9f, 0, text);
    const ImVec2 pos(c.x-ts.x*.5f,c.y-ts.y*.5f);
    dl->AddText(font,size,ImVec2(pos.x+1,pos.y+1),Shadow,text);
    dl->AddText(font,size,pos,color,text);
}
}
