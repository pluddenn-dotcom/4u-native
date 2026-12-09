// PC-only radial menu prototype. All UI state is on the app thread;
// the game thread publishes the pouch and accepts validated selection requests.
// Uses original localized names and item artwork from the running game.
// Direct use follows normal touch-shortcut gates; no automatic sheathe yet.
#pragma once
#include "app_settings.h"
#include "hooks.h"
#include "mh4u_ui_style.h"
#include "imgui_internal.h"  // RegisterUserTexture
#include "platform/weapon_names.h"
#include <cstring>
#include <string>
#include <vector>
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace RadialMenu {
inline bool enabled=false, auto_use=true, open=false, last_l=false, armed=false, wait_neutral=false;
inline int language=-1;
inline bool use_available=false;
inline Port::Hooks::GameState::RadialItem looks[4][8]{};
inline ImTextureData* atlas_texture=nullptr;
inline int atlas_language=-1;
inline int wheel=0, selected=-1, configured[4][8]{}, ids[4][8]{}, counts[4][8]{};
inline float size=.22f, x=.76f, y=.66f;
inline constexpr float pi=3.14159265358979323846f;
inline bool Visible() { return open; }
inline void ReadSettings() {
    enabled=app_setting_bool("ModernTweaks","RadialMenu",false);
    auto_use=app_setting_bool("RadialMenu","AutoUse",true);
    size=std::clamp(app_setting_int("RadialMenu","Size",22),12,35)/100.f;
    x=std::clamp(app_setting_int("RadialMenu","X",76),0,100)/100.f;
    y=std::clamp(app_setting_int("RadialMenu","Y",66),0,100)/100.f;
    for(int w=0;w<4;++w) for(int i=0;i<8;++i) {
        char key[40]; std::snprintf(key,sizeof(key),"Wheel%dSlot%d",w+1,i+1);
        configured[w][i]=std::clamp(app_setting_int("RadialMenu",key,-1),-1,1935);
    }
    Port::Hooks::SetRadialMenuEnabled(enabled);
}
inline void Fill(const Port::Hooks::GameState& g) {
    int unique[Port::Hooks::RADIAL_POUCH_SLOTS]{}, n=0;
    for(const auto& item:g.radial_pouch) {
        if (!item.id || !item.count) continue;
        if(std::find(unique,unique+n,item.id)==unique+n) unique[n++]=item.id;
    }
    for(int w=0;w<4;++w) for(int i=0;i<8;++i) {
        const int index=w*8+i;
        ids[w][i]=configured[w][i]>=0?configured[w][i]:(index<n?unique[index]:0);
        counts[w][i]=0;
        looks[w][i]={};
        for(const auto& item:g.radial_pouch)
            if(item.id && item.id==ids[w][i]) {
                counts[w][i]+=item.count;
                looks[w][i]=item;
            }
    }
}
// Return true while the wheel owns L1 and the camera stick. Switching uses
// D-pad up/down; the ordinary D-pad item bar is untouched outside the wheel.
inline bool Update(bool allowed,bool l,float sx,float sy,int wheel_delta,const Port::Hooks::GameState& g) {
    const bool rising=l&&!last_l;
    last_l=l;
    const float magnitude=std::hypot(sx,sy);
    if(!enabled || !allowed || !g.radial_pouch_valid) {
        if(enabled) Port::Hooks::CancelRadialItemRequest();
        open=false; selected=-1; armed=false; wait_neutral=false;
        return false;
    }
    language=g.radial_language;
    use_available=g.radial_use_available;
    if(!open && rising) {
        mh4n::platform::weapon_names::Prepare(language);
        open=true; selected=-1; armed=magnitude<.25f; wait_neutral=false;
        Fill(g);
    }
    if(open && !l) {
        if(armed && selected>=0 && magnitude>.25f && ids[wheel][selected] && counts[wheel][selected]>0)
            Port::Hooks::RequestRadialItemSelection(static_cast<std::uint16_t>(ids[wheel][selected]),g.frame,auto_use && use_available);
        open=false; selected=-1; armed=false; wait_neutral=magnitude>.25f;
        return true;
    }
    if(!open) {
        if(magnitude<.25f) wait_neutral=false;
        return wait_neutral;
    }
    if(wheel_delta) {
        wheel=(wheel+wheel_delta+4)%4;
        selected=-1; armed=magnitude<.25f;
    }
    // Preserve the assignments captured when opened, even if a slot disappears.
    for(int w=0;w<4;++w) for(int i=0;i<8;++i) {
        counts[w][i]=0;
        for(const auto& item:g.radial_pouch)
            if(item.id && item.id==ids[w][i]) {
                counts[w][i]+=item.count;
                looks[w][i]=item;
            }
    }
    if(magnitude<.25f) { armed=true; selected=-1; }
    else if(armed && magnitude>.55f) {
        // y is up. Slot zero is twelve o'clock, then clockwise.
        const float angle=std::atan2(sx,sy);
        selected=(static_cast<int>(std::floor(angle/(pi/4)+.5f))+8)%8;
    }
    return true;
}
inline ImTextureData* ItemTexture() {
    if(atlas_texture && atlas_language==language) return atlas_texture;
    std::vector<std::uint8_t> rgba;
    if(!mh4n::platform::weapon_names::ItemAtlas(language,&rgba)) return nullptr;
    if(!atlas_texture) {
        atlas_texture=IM_NEW(ImTextureData)();
        atlas_texture->Create(ImTextureFormat_RGBA32,256,512);
        std::memcpy(atlas_texture->Pixels,rgba.data(),rgba.size());
        ImGui::RegisterUserTexture(atlas_texture);
    } else {
        if(atlas_texture->Status!=ImTextureStatus_OK) return nullptr;
        std::memcpy(atlas_texture->Pixels,rgba.data(),rgba.size());
        ImTextureRect all;
        all.x=all.y=0; all.w=256; all.h=512;
        atlas_texture->UpdateRect=all;
        atlas_texture->Updates.resize(0);
        atlas_texture->Updates.push_back(all);
        atlas_texture->SetStatus(ImTextureStatus_WantUpdates);
    }
    atlas_language=language;
    return atlas_texture;
}
inline std::string ItemName(int id) {
    if(!id) return "Empty";
    auto name=mh4n::platform::weapon_names::Item(language,id);
    return name.empty()?"Item "+std::to_string(id):name;
}
inline void Draw(const SDL_FRect& top) {
    if(!open || top.w<=0 || top.h<=0) return;
    using namespace Mh4uUi;
    auto* dl=ImGui::GetBackgroundDrawList();
    const float r=std::min(top.h*size,top.w*.42f);
    const float pad=r+5;
    ImTextureData* icons=ItemTexture();
    const float cx=std::clamp(top.x+top.w*x,top.x+pad,std::max(top.x+pad,top.x+top.w-pad));
    const float cy=std::clamp(top.y+top.h*y,top.y+pad,std::max(top.y+pad,top.y+top.h-pad-r*.19f));
    const ImVec2 c(cx,cy);
    auto point=[&](float a,float radius){return ImVec2(c.x+std::sin(a)*radius,c.y-std::cos(a)*radius);};
    for(int i=0;i<8;++i) {
        const float a=i*pi/4;
        const float lo=a-pi/8+.018f, hi=a+pi/8-.018f;
        const ImVec2 wedge[]={point(lo,r*.38f),point(lo,r),point(hi,r),point(hi,r*.38f)};
        const bool lit=selected==i, available=counts[wheel][i]>0;
        Polygon(dl,wedge,4,lit?IM_COL32(119,78,27,245):Wood,Shadow,std::max(2.f,r*.035f));
        Polygon(dl,wedge,4,lit?IM_COL32(119,78,27,245):Wood,lit?Gold:Ochre,std::max(1.f,r*.012f));
        Diamond(dl,point(a,r*.93f),r*.025f,lit?Gold:Muted);
        const ImVec2 cell=point(a,r*.68f);
        const float h=r*.105f;
        const ImVec2 tile[]={{cell.x-h*1.35f,cell.y},{cell.x,cell.y-h*1.35f},
                             {cell.x+h*1.35f,cell.y},{cell.x,cell.y+h*1.35f}};
        Polygon(dl,tile,4,Dark,lit?Gold:Ochre,std::max(1.f,r*.01f));
        const auto& art=looks[wheel][i];
        if(icons && art.shape>=0 && art.shape<120 && ids[wheel][i]) {
            const int ix=(art.shape%10)*24, iy=208+(art.shape/10)*24;
            const ImU32 tint=available?art.tint:(art.tint&0x00ffffffu)|0x55000000u;
            const float s=r*.125f;
            dl->AddImage(icons->GetTexRef(),ImVec2(cell.x-s,cell.y-s),ImVec2(cell.x+s,cell.y+s),
                         ImVec2((ix+.1f)/256.f,(iy+.1f)/512.f),
                         ImVec2((ix+23.9f)/256.f,(iy+23.9f)/512.f),tint);
        } else {
            const auto label=ids[wheel][i]?std::to_string(ids[wheel][i]):std::string("-");
            CenterText(dl,cell,r*.088f,available?Parchment:Muted,label.c_str());
        }
        if(ids[wheel][i]) {
            char qty[16]; std::snprintf(qty,sizeof(qty),"%d",counts[wheel][i]);
            CenterText(dl,ImVec2(cell.x,cell.y+h+r*.075f),r*.09f,available?Parchment:Muted,qty);
        }
    }
    ImVec2 inner[8]; for(int i=0;i<8;++i) inner[i]=point((i+.5f)*pi/4,r*.35f);
    Polygon(dl,inner,8,Dark,Ochre,std::max(1.f,r*.014f));
    char page[16];std::snprintf(page,sizeof(page),"Wheel %d",wheel+1);
    CenterText(dl,ImVec2(cx,cy-r*.07f),r*.105f,Gold,page);
    CenterText(dl,ImVec2(cx,cy+r*.09f),r*.075f,Parchment,"L1");
    for(int i=0;i<4;++i) Diamond(dl,ImVec2(cx+(i-1.5f)*r*.11f,cy+r*1.065f),r*.027f,i==wheel?Gold:Muted);
    const std::string name=selected>=0?ItemName(ids[wheel][selected]):std::string(auto_use&&use_available?"Release L1 to use":"Release L1 to select");
    CenterText(dl,ImVec2(cx,cy+r*1.18f),r*.085f,Parchment,name.c_str());
}
}
