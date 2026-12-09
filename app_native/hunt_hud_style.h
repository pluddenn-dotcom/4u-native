// Original procedural in-game-style overlay frames; no bundled game assets.
#pragma once
#include "imgui.h"
#include <algorithm>
#include <initializer_list>
namespace HuntHudStyle {
inline constexpr ImU32 Wood=IM_COL32(68,46,28,248), Edge=IM_COL32(32,24,17,255),
    Brass=IM_COL32(183,142,83,255), Teal=IM_COL32(40,84,83,255),
    Cream=IM_COL32(250,231,183,255), Amber=IM_COL32(255,184,67,255);
inline void frame(ImDrawList* dl, ImVec2 a, ImVec2 b, float line, bool selected) {
    dl->AddRect(a,b,Edge,0,line*2.8f);
    dl->AddRect(a,b,selected?Amber:Brass,0,line);
    const float d=std::max(3.f,line*2);
    for(ImVec2 c:{a,ImVec2(b.x,a.y),ImVec2(a.x,b.y),b})
        dl->AddQuadFilled(ImVec2(c.x,c.y-d),ImVec2(c.x+d,c.y),ImVec2(c.x,c.y+d),
                          ImVec2(c.x-d,c.y),selected?Amber:Brass);
}
inline void plate(ImDrawList* dl, ImVec2 a, ImVec2 b, float line, bool selected=false,bool header=false) {
    dl->AddRectFilled(ImVec2(a.x+line,a.y+2*line),ImVec2(b.x+line,b.y+2*line),IM_COL32(0,0,0,135));
    dl->AddRectFilledMultiColor(a,b,selected?IM_COL32(153,101,39,250):IM_COL32(91,63,38,248),
        selected?IM_COL32(121,76,28,250):Wood,IM_COL32(49,33,22,248),IM_COL32(59,40,25,248));
    for(int i=1;i<5;++i){
        float y=a.y+(b.y-a.y)*i/5.f;
        dl->AddLine(ImVec2(a.x+line,y),ImVec2(b.x-line,y+line*.35f),IM_COL32(27,18,12,45),std::max(1.f,line*.45f));
    }
    if(header){
        const float h=std::min((b.y-a.y)*.18f,line*5);
        dl->AddRectFilled(ImVec2(a.x+line,a.y+line),ImVec2(b.x-line,a.y+line+h),Teal);
        for(float x=a.x+2*line;x+4*line<b.x-line;x+=5*line)
            dl->AddLine(ImVec2(x,a.y+line),ImVec2(x+3*line,a.y+line+h),IM_COL32(112,147,122,130),line*.65f);
    }
    frame(dl,a,b,line,selected);
}
}
