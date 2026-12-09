// PC-only radial shortcut wheel. All state is on the app thread.
// Uses the game's existing configured shortcut cells and native touch input; no guest memory writes.
#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "app_settings.h"
#include "hooks.h"
#include "hunt_hud_style.h"
#include "quick_items.h"
#include "shared_screens.h"

namespace RadialItems {
using State=Port::Hooks::GameState;
inline bool focused=false,active=false,capture=false,camera_block=false,ready=false;
inline bool armed=false,was_down=false,stick_armed=false,draining=false;
inline SDL_JoystickID owner=0;
inline int slot=-1,cells=0,area=-1,selected=-1,tap_cell=-1;
inline std::uint32_t opened_frame=0;
inline Uint64 tap_until=0;
inline constexpr float Pi=3.14159265358979323846f;
inline bool enabled(){
    static unsigned version=~0u; static bool value=false;
    if(version!=app_settings_version()){
        version=app_settings_version(); value=app_setting_bool("ModernTweaks","RadialItems",false);
    }
    return value;
}
inline bool valid(const State& g){
    return g.place==State::PLACE_QUEST && g.front_end!=1 && g.menu==0 && g.item_bar_shown==1 &&
           g.touch_items_slot>=0 && g.touch_items_slot<6 && (!g.touch_items_wide || g.touch_items_slot<3);
}
inline bool same(const State& g){
    return valid(g) && g.touch_items_slot==slot && (g.touch_items_wide?4:2)==cells &&
           Port::Hooks::MapLayoutSeen()==area && g.frame>=opened_frame;
}
inline void cancel(){
    active=ready=false; selected=tap_cell=-1; tap_until=0; armed=false;
}
inline bool special_button_owned(SDL_Gamepad* pad,SDL_JoystickID id){
    return focused && enabled() && pad && ((owner==id && (active||capture||draining)) ||
        (SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) && valid(Port::Hooks::CurrentGameState())));
}
inline void update(SDL_Gamepad* pad,SDL_JoystickID id,bool allowed){
    const auto now=SDL_GetTicks();
    const auto g=Port::Hooks::CurrentGameState();
    const bool down=pad && SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
    const float x=pad?SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_RIGHTX)/32768.f:0.f;
    const float y=pad?-SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_RIGHTY)/32768.f:0.f;
    const float mag=std::hypot(x,y);
    capture=false;
    if(owner!=id){
        capture=active||tap_until!=0; cancel(); owner=id; was_down=down; draining=capture;
    }
    const bool usable=focused && allowed && enabled() && pad && valid(g);
    if(!usable || ((active||tap_until) && !same(g))){
        const bool owned=active||tap_until!=0;
        cancel(); capture=capture||owned; draining=draining||owned;
        if(mag<.28f) draining=false;
        camera_block=capture||draining; was_down=down; return;
    }
    if(tap_until && now>=tap_until){ tap_until=0; tap_cell=-1; }
    if(tap_until && down){ cancel(); capture=true; }
    if(!down) armed=true;
    if(!active && !tap_until && down && !was_down && armed){
        active=true; ready=false; selected=-1; armed=false; stick_armed=mag<.28f;
        slot=g.touch_items_slot; cells=g.touch_items_wide?4:2; area=Port::Hooks::MapLayoutSeen(); opened_frame=g.frame;
    }
    if(active){
        capture=true;
        if(mag<.28f) {stick_armed=true; selected=-1;}
        else if(stick_armed && mag>=.52f){
            if(cells==2) selected=std::abs(x)>std::abs(y)?(x<0.f?0:1):-1;
            else selected=(int(std::floor(std::atan2(x,y)/(Pi/2.f)+.5f))+4)%4;
        }
        if(!down){
            if(ready && selected>=0 && selected<cells && stick_armed && same(g)){
                tap_cell=selected; tap_until=now+150;
            }
            active=ready=false; selected=-1; draining=mag>=.28f;
        }
    }
    // A held L1 on enabling/entering a hunt must first be released.
    if(tap_until || (down && !active)) capture=true;
    if(mag<.28f) draining=false;
    camera_block=capture||draining; was_down=down;
}
inline void bottom_frame(std::uint32_t frame){
    if(!active) return;
    const auto g=Port::Hooks::CurrentGameState();
    ready=same(g) && frame && frame>=opened_frame+2 && g.frame>=frame && g.frame-frame<=45;
}
inline int touch(int* tx,int* ty){
    if(!tap_until) return -1;
    const auto g=Port::Hooks::CurrentGameState();
    if(!focused || SDL_GetTicks()>=tap_until || !same(g) || tap_cell<0 || tap_cell>=cells){
        tap_until=0; tap_cell=-1; return 0;
    }
    float crop[4]; quick_items_crop(slot,cells==4,crop);
    *tx=std::clamp(int((crop[0]+(tap_cell+.5f)/cells*(crop[2]-crop[0]))*320),0,319);
    *ty=std::clamp(int((crop[1]+crop[3])*.5f*240),0,239);
    return 1;
}
inline float radius(int w,int h){return std::min(w*.17f,h*.18f);}
inline ImVec2 centre(int w,int h){
    float r=radius(w,h);
    return ImVec2(std::clamp(w*.72f,r*1.6f,w-r*1.6f),std::clamp(h*.61f,r*1.6f,h-r*1.6f));
}
inline SDL_FRect tile(int w,int h,int i){
    float r=radius(w,h); ImVec2 c=centre(w,h);
    float angle=cells==2?(i==0?-Pi/2.f:Pi/2.f):i*Pi/2.f, tw=r*.84f, th=tw*68.f/80.f;
    return SDL_FRect{c.x+std::sin(angle)*r-tw/2,c.y-std::cos(angle)*r-th/2,tw,th};
}
inline void draw_tiles(SharedScreenView& view,int w,int h){
    if(!active||!ready||!view.texture||w<=0||h<=0) return;
    float crop[4]; quick_items_crop(slot,cells==4,crop);
    float sw=(crop[2]-crop[0])/cells;
    for(int i=0;i<cells;++i){
        const SDL_FRect part{crop[0]+i*sw,crop[1],sw,crop[3]-crop[1]};
        shared_screens_draw_part(view,part,tile(w,h,i),w,h,255);
    }
}
inline void draw_overlay(int w,int h){
    if(!active||w<=0||h<=0) return;
    using namespace HuntHudStyle;
    ImDrawList* dl=ImGui::GetBackgroundDrawList(); ImVec2 c=centre(w,h);
    float r=radius(w,h),line=std::max(1.5f,r*.022f);
    dl->AddCircle(c,r*.61f,Edge,48,line*3); dl->AddCircle(c,r*.61f,Brass,48,line);
    for(int i=0;i<cells;++i){
        SDL_FRect q=tile(w,h,i); ImVec2 a(q.x,q.y),b(q.x+q.w,q.y+q.h);
        if(!ready) plate(dl,a,b,line,i==selected); else frame(dl,a,b,line,i==selected);
    }
    ImVec2 a(c.x-r*.49f,c.y-r*.22f),b(c.x+r*.49f,c.y+r*.22f);
    plate(dl,a,b,line,false,true);
    ImFont* font=ImGui::GetFont(); float size=r*.115f;
    const char* label=!ready?"Preparing...":selected<0?"Item shortcuts":"Release L1";
    ImVec2 m=font->CalcTextSizeA(size,10000.f,0.f,label);
    dl->AddText(font,size,ImVec2(c.x-m.x/2,c.y-m.y/2),Cream,label);
    const char* help="Centre stick to cancel"; float small=r*.09f;
    ImVec2 hs=font->CalcTextSizeA(small,10000.f,0.f,help);
    dl->AddText(font,small,ImVec2(c.x-hs.x/2,c.y+r*.29f),Cream,help);
}
}
