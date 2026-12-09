// PC-only inventory radial. Game memory is read/selected on the emulation thread;
// the main thread uses a bounded, mapped item-use pulse after a matching snapshot.
#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include "app_settings.h"
#include "hooks.h"
#include "hunt_hud_style.h"

namespace RadialItems {
using State=Port::Hooks::GameState;
inline constexpr int Pages=4, Sectors=8;
inline constexpr float Pi=3.14159265358979323846f;
// A light deliberate flick, with hysteresis to ignore neutral jitter.
inline constexpr float FlickSelect=.40f, FlickNeutral=.30f;
inline bool focused=false,active=false,capture=false,camera_block=false;
inline bool armed=false,was_down=false,stick_armed=false,draining=false;
// Page order is clockwise from Up; preserve existing slot numbering.
inline constexpr const char* PageNames[Pages]={"UP","RIGHT","DOWN","LEFT"};
inline constexpr SDL_GamepadButton PageButtons[Pages]={
    SDL_GAMEPAD_BUTTON_DPAD_UP,SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
    SDL_GAMEPAD_BUTTON_DPAD_DOWN,SDL_GAMEPAD_BUTTON_DPAD_LEFT};
inline unsigned prev_dpad=0;
inline bool prev_r3=false,prev_l3=false,edited=false;
inline SDL_JoystickID owner=0;
inline int area=-1,selected=-1,page=0;
inline std::uint32_t opened_frame=0,request=0,pulse_frame=0;
inline std::uint16_t pending_id=0;
inline Uint64 request_until=0,pulse_until=0;
inline std::array<int,Pages*Sectors> assignments{};
inline std::array<std::uint16_t,Pages*Sectors> wheel{};
inline bool use_button=false;

inline std::string key(int i){return "Slot"+std::to_string(i+1);}
inline bool enabled(){
    static unsigned version=~0u; static bool value=false;
    if(version!=app_settings_version()){
        version=app_settings_version();
        value=app_setting_bool("ModernTweaks","RadialItems",false);
        Port::Hooks::SetRadialInventory(value);
        for(int i=0;i<Pages*Sectors;++i)
            assignments[i]=std::clamp(app_setting_int("RadialItems",key(i).c_str(),-1),-1,65535);
    }
    return value;
}
inline bool valid(const State& g){
    return g.place==State::PLACE_QUEST && g.front_end!=1 && g.menu==0 &&
           g.item_bar_shown==1 && g.pouch_valid;
}
inline bool same(const State& g){
    return valid(g) && Port::Hooks::MapLayoutSeen()==area && g.frame>=opened_frame;
}
inline int count(const State& g,int id){
    if(id<=0) return 0;
    int n=0;
    for(const auto& item:g.pouch) if(item.id==id) n+=item.count;
    return n;
}
inline std::string name(const State& g,int id){
    if(id<=0) return "Empty";
    std::string n=Port::Hooks::RadialItemName(g.pouch_language,id);
    return n.empty()?"Item "+std::to_string(id):n;
}
inline void clear_activation(){
    if(request) Port::Hooks::CancelRadialSelection(request);
    request=0; pending_id=0; request_until=pulse_until=0; use_button=false;
}
inline void cancel(){
    clear_activation();
    active=false; selected=-1; armed=false; stick_armed=false; edited=false;
}
inline bool special_button_owned(SDL_Gamepad* pad,SDL_JoystickID id){
    return focused && enabled() && pad && ((owner==id && (active||capture||draining)) ||
        (SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) && valid(Port::Hooks::CurrentGameState())));
}
inline void fill(const State& g){
    // Defaults follow the ordinary pouch; explicit overrides are persistent item IDs.
    // A missing assigned ID stays in place, greyed out, across reordering and quests.
    for(int i=0;i<Pages*Sectors;++i){
        const int automatic=i<Port::Hooks::RADIAL_POUCH_SLOTS && g.pouch[i].count?g.pouch[i].id:0;
        wheel[i]=static_cast<std::uint16_t>(assignments[i]<0?automatic:assignments[i]);
    }
}
inline void assign(int i,int id){
    assignments[i]=id;
    wheel[i]=static_cast<std::uint16_t>(id);
    app_setting_set_int("RadialItems",key(i).c_str(),id);
    app_settings_save();
    edited=true; // editing must never also use an item on stick return
}
inline void update(SDL_Gamepad* pad,SDL_JoystickID id,bool allowed){
    const auto now=SDL_GetTicks();
    const auto g=Port::Hooks::CurrentGameState();
    const bool down=pad && SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
    unsigned dpad=0;
    for(int i=0;i<Pages;++i)
        if(pad && SDL_GetGamepadButton(pad,PageButtons[i])) dpad|=1u<<i;
    const unsigned page_edges=dpad & ~prev_dpad;
    // Ignore simultaneous directions rather than arbitrarily choosing a wheel.
    int direct_page=-1;
    for(int i=0;i<Pages;++i)
        if(page_edges==(1u<<i) && dpad==(1u<<i)) direct_page=i;
    const bool r3=pad && SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_RIGHT_STICK);
    const bool l3=pad && SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_LEFT_STICK);
    const bool assign_edge=r3&&!prev_r3,clear_edge=l3&&!prev_l3;
    prev_dpad=dpad;prev_r3=r3;prev_l3=l3;
    const float x=pad?SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_RIGHTX)/32768.f:0.f;
    const float y=pad?-SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_RIGHTY)/32768.f:0.f;
    const float mag=std::hypot(x,y);
    capture=false; use_button=false;
    const bool feature=enabled();
    if(owner!=id){
        capture=active||request||pulse_until; cancel(); owner=id; was_down=down; draining=capture;
    }
    const bool usable=focused && allowed && feature && pad && valid(g);
    if(!usable || ((active||request||pulse_until) && !same(g))){
        const bool owned=active||request||pulse_until;
        cancel(); capture=capture||owned; draining=draining||owned;
        if(mag<.28f) draining=false;
        camera_block=capture||draining; was_down=down; return;
    }
    // L1 can remain held throughout selection and activation. A new L1 press
    // after closing the wheel, however, must not inherit a pending command.
    if((request||pulse_until) && (g.weapon_drawn!=0 || (!active && down && !was_down))){
        clear_activation(); capture=true;
    }
    if(request){
        capture=true;
        if(now>=request_until){clear_activation();}
        else if(g.radial_ack==request){
            request=0;
            if(g.radial_ack_ok && g.selected_item==pending_id && count(g,pending_id)>0){
                pulse_until=now+95; pulse_frame=g.frame;
            }else clear_activation();
        }
    }
    if(pulse_until){
        capture=true;
        if(now>=pulse_until || g.frame<pulse_frame || g.frame-pulse_frame>=2 ||
           g.selected_item!=pending_id || !count(g,pending_id)){
            pulse_until=0;pending_id=0;
        }else use_button=true;
    }
    if(!down) armed=true;
    if(!active && !request && !pulse_until && down && !was_down && armed && !capture){
        active=true;selected=-1;armed=false;edited=false;stick_armed=mag<=FlickNeutral;
        area=Port::Hooks::MapLayoutSeen();opened_frame=g.frame;fill(g);
    }
    if(active){
        capture=true;
        if(!down){
            // L1 release closes the wheel. An unfinished flick is cancelled;
            // an already committed flick can finish its bounded native pulse.
            active=false;selected=-1;edited=false;stick_armed=false;
            draining=mag>FlickNeutral;
        }else{
            if(direct_page>=0 && direct_page!=page){
                page=direct_page;
                // Switching wheels cancels an unfinished flick. Require neutral
                // before accepting another tilt, never use a slot on the new page
                // merely because the stick was already pointing at that angle.
                selected=-1;edited=false;stick_armed=mag<=FlickNeutral;
            }
            if(mag>=FlickSelect && stick_armed && !edited){
                selected=(int(std::floor(std::atan2(x,y)/(Pi/4.f)+.5f))+8)%8;
            }
            if(selected>=0 && mag>FlickNeutral){
                if(assign_edge && g.selected_item>0) assign(page*Sectors+selected,g.selected_item);
                else if(clear_edge) assign(page*Sectors+selected,0);
            }
            if(mag<=FlickNeutral){
                // Returning to centre commits exactly one completed flick.
                // Holding an angle never consumes repeatedly. No delayed queue
                // if another item command is already pending.
                if(selected>=0 && stick_armed && !edited && !request && !pulse_until &&
                   same(g) && g.weapon_drawn==0){
                    const auto item=wheel[page*Sectors+selected];
                    if(count(g,item)>0){
                        pending_id=item;
                        request=Port::Hooks::RequestRadialSelection(item,g.frame);
                        request_until=now+200;
                        if(!request) pending_id=0;
                    }
                }
                selected=-1;edited=false;stick_armed=true;
            }
        }
    }
    if(request||pulse_until||(down&&!active)) capture=true;
    if(mag<.28f) draining=false;
    camera_block=capture||draining;was_down=down;
}
inline float radius(int w,int h){return std::min(w*.17f,h*.205f);}
inline ImVec2 centre(int w,int h){
    float r=radius(w,h);
    return ImVec2(std::clamp(w*.72f,r*1.6f,w-r*1.6f),std::clamp(h*.61f,r*1.6f,h-r*1.6f));
}
inline SDL_FRect tile(int w,int h,int i){
    float r=radius(w,h);ImVec2 c=centre(w,h);
    const float a=i*Pi/4.f,tw=r*.66f,th=r*.48f;
    return SDL_FRect{c.x+std::sin(a)*r-tw/2,c.y-std::cos(a)*r-th/2,tw,th};
}
inline void centred(ImDrawList* dl,ImFont* font,float size,ImVec2 p,float width,ImU32 colour,const std::string& str){
    ImVec2 m=font->CalcTextSizeA(size,10000.f,0.f,str.c_str());
    if(m.x>width && m.x>0){size*=width/m.x;m=font->CalcTextSizeA(size,10000.f,0.f,str.c_str());}
    dl->AddText(font,size,ImVec2(p.x-m.x/2,p.y-m.y/2),colour,str.c_str());
}
inline void draw_overlay(int w,int h){
    if(!active||w<=0||h<=0) return;
    using namespace HuntHudStyle;
    const auto g=Port::Hooks::CurrentGameState();
    ImDrawList* dl=ImGui::GetBackgroundDrawList();ImFont* font=HuntHudStyle::font();ImVec2 c=centre(w,h);
    float r=radius(w,h),line=std::max(1.5f,r*.014f);
    dl->AddCircle(c,r*.68f,Edge,64,line*3);
    dl->AddCircle(c,r*.68f,Brass,64,line);
    for(int i=0;i<Sectors;++i){
        SDL_FRect q=tile(w,h,i);ImVec2 a(q.x,q.y),b(q.x+q.w,q.y+q.h);
        const auto id=wheel[page*Sectors+i];const int n=count(g,id);
        plate(dl,a,b,line,i==selected);
        const ImU32 colour=n?Cream:IM_COL32(158,147,127,255);
        centred(dl,font,r*.105f,ImVec2(q.x+q.w/2,q.y+q.h*.39f),q.w*.88f,colour,name(g,id));
        centred(dl,font,r*.09f,ImVec2(q.x+q.w/2,q.y+q.h*.74f),q.w*.86f,colour,
                !id?"—":n?"x"+std::to_string(n):"Not carried");
    }
    ImVec2 a(c.x-r*.56f,c.y-r*.27f),b(c.x+r*.56f,c.y+r*.27f);
    window(dl,a,b,line);
    header_pattern(dl,ImVec2(a.x+line,a.y+line),ImVec2(b.x-line,c.y-r*.065f),line);
    centred(dl,font,r*.105f,ImVec2(c.x,c.y-r*.13f),r, Amber,"ITEMS "+std::to_string(page+1)+" / 4  "+PageNames[page]);
    const auto id=selected>=0?wheel[page*Sectors+selected]:0;
    centred(dl,font,r*.115f,ImVec2(c.x,c.y+r*.04f),r, id&&count(g,id)?Amber:Cream,
            selected>=0?name(g,id):"Choose item");
    const std::string action=edited?"Shortcut saved":request||pulse_until?"Using item...":g.weapon_drawn!=0?"Sheathe first":id&&count(g,id)?"Return stick to use":"Flick stick to use";
    centred(dl,font,r*.085f,ImVec2(c.x,c.y+r*.18f),r, Cream,action);
    for(int i=0;i<Pages;++i){
        const float spacing=r*.66f;
        const ImVec2 p(c.x+(i-1.5f)*spacing,c.y+r*1.34f);
        const ImVec2 pa(p.x-spacing*.46f,p.y-r*.08f),pb(p.x+spacing*.46f,p.y+r*.08f);
        plate(dl,pa,pb,std::max(1.f,line*.65f),i==page);
        centred(dl,font,r*.083f,p,spacing*.85f,i==page?Amber:Cream,
                std::string(PageNames[i])+" "+std::to_string(i+1));
    }
    centred(dl,font,r*.082f,ImVec2(c.x,c.y+r*1.48f),r*3, Cream,"R3: assign selected item   |   L3: clear");
}
}
