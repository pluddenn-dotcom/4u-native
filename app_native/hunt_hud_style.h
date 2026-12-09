// Original procedural approximation of MH4U's own dark menu plates.
// Reference: native pause menu: black backing, dark red-brown geometric
// header, pale text, rounded inset rows and a yellow selection outline.
#pragma once
#include "imgui.h"
#include <algorithm>
#include <initializer_list>
namespace HuntHudStyle {
inline constexpr ImU32 Wood=IM_COL32(29,13,9,255), Edge=IM_COL32(3,2,1,255),
    Brass=IM_COL32(80,44,21,255), Teal=IM_COL32(27,198,13,255),
    Cream=IM_COL32(232,227,225,255), Amber=IM_COL32(255,235,0,255);
inline ImFont* menu_font=nullptr;
inline ImFont* font(){return menu_font?menu_font:ImGui::GetFont();}
inline void frame(ImDrawList* dl, ImVec2 a, ImVec2 b, float line, bool selected) {
    dl->AddRect(a,b,Edge,0,line*2);
    dl->AddRect(a,b,selected?Amber:Brass,std::max(0.f,line*2),line);
}
inline void header_pattern(ImDrawList* dl,ImVec2 a,ImVec2 b,float line){
    dl->AddRectFilled(a,b,IM_COL32(65,24,5,255));
    const float h=b.y-a.y,step=std::max(line*5,h*.46f);
    dl->PushClipRect(a,b,true);
    for(float x=a.x-step;x<b.x+step;x+=step*2){
        for(float k:{.50f,.85f}){
            const float d=step*k,cy=(a.y+b.y)*.5f;
            dl->AddQuad(ImVec2(x,cy-d),ImVec2(x+d,cy),ImVec2(x,cy+d),ImVec2(x-d,cy),
                        IM_COL32(93,39,12,105),std::max(1.f,line*.85f));
        }
    }
    dl->PopClipRect();
    dl->AddRect(a,b,Edge,0,std::max(1.f,line));
}
inline void window(ImDrawList* dl,ImVec2 a,ImVec2 b,float line){
    dl->AddRectFilled(ImVec2(a.x+line,a.y+line),ImVec2(b.x+line,b.y+line),IM_COL32(0,0,0,120));
    dl->AddRectFilled(a,b,Edge);
    dl->AddRect(a,b,IM_COL32(65,25,8,255),0,std::max(1.f,line));
    const float pitch=std::max(7.f,line*5);
    for(float y=a.y+pitch;y+pitch*.45f<b.y;y+=pitch){
        dl->AddRectFilled(ImVec2(a.x-line*1.3f,y),ImVec2(a.x+line,y+pitch*.45f),Edge);
        dl->AddRectFilled(ImVec2(b.x-line,y),ImVec2(b.x+line*1.3f,y+pitch*.45f),Edge);
    }
}
inline void plate(ImDrawList* dl, ImVec2 a, ImVec2 b, float line, bool selected=false,bool header=false) {
    if(header){header_pattern(dl,a,b,line);return;}
    const float round=std::min((b.y-a.y)*.19f,line*3);
    const float in=std::max(2.f,line*1.6f);
    dl->AddRectFilled(a,b,selected?IM_COL32(76,49,1,255):IM_COL32(35,13,9,255),round);
    if(b.x-a.x>2*in && b.y-a.y>2*in){
        dl->AddRectFilled(ImVec2(a.x+in,a.y+in),ImVec2(b.x-in,b.y-in),
            selected?IM_COL32(91,59,1,255):IM_COL32(42,17,12,255),round*.65f);
        const float h=(b.y-a.y)*.22f;
        dl->AddRectFilled(ImVec2(a.x+2*in,a.y+in),ImVec2(b.x-2*in,a.y+in+h),
            selected?IM_COL32(109,77,8,255):IM_COL32(50,22,17,255),round*.5f);
    }
    dl->AddRect(a,b,selected?Amber:IM_COL32(22,9,6,255),round,selected?line*1.4f:line);
}
}
