#include "screefall.h"
#include <algorithm>
#include <cmath>
#include <chrono>
namespace screefall {
namespace {
constexpr float r=.035f,pitch=.069f;
constexpr unsigned snow=0,rock=1,gate=2,board=3,riftLower=6,crownGrit=7;
bool isWhiteout(Course c){return c==Course::Whiteout||c==Course::WhiteoutXL;}
constexpr float startX=-1.95f,finishX=3.15f;
}
float courseStart(Course c){return c==Course::WhiteoutGrand?-2.75f:c==Course::CrownBasin?-2.75f:c==Course::RiftCrossing?-2.75f:c==Course::BlackNeedle?-2.85f:isWhiteout(c)?-3.35f:c==Course::RidgeChute?-2.65f:startX;}
float courseFinish(Course c){return c==Course::WhiteoutGrand?22.5f:c==Course::CrownBasin?15.1f:c==Course::RiftCrossing?12.1f:c==Course::BlackNeedle?14.80f:isWhiteout(c)?9.8f:c==Course::RidgeChute?6.10f:finishX;}
float courseWidth(Course c){return c==Course::WhiteoutGrand?2.02f:c==Course::CrownBasin?2.02f:c==Course::RiftCrossing?2.02f:c==Course::BlackNeedle?2.04f:isWhiteout(c)?1.87f:c==Course::RidgeChute?1.59f:1.19f;}
// Handcrafted headwall, squeezed throat, and fan-shaped runout.
float needleChannel(float x){
    return 1.70f-.82f*std::exp(-std::pow((x-4.8f)*.30f,2.f))+.36f*std::clamp((x-8.f)*.20f,0.f,1.f);
}
float terrain(float x,float z,Course course) {
    if(course==Course::WhiteoutGrand){
        // A continuous headwall, central traverse shelf and accelerating lower face,
        // then a shallow runout. All sectors share the same native bed.
        const float h=12.45f-.53f*(x+5.53f)+.16f*std::max(x-3.0f,0.f)
            -.16f*std::max(x-9.5f,0.f)+.31f*std::max(x-17.5f,0.f);
        const float center=.18f*std::sin(x*.42f);
        const float d=z-center,bank=std::max(0.f,std::abs(d)-1.55f);
        return h+.10f*d*d+1.25f*bank*bank+.15f*std::exp(-std::pow((x-9.3f)*1.25f,2.f))
            +.035f*std::sin(x*2.0f)*std::cos(z*2.4f);
    }
    if(course==Course::CrownBasin){
        // Two high channels converge into one steep central bowl; the outer
        // shoulders stay high and can be used to wait and re-enter the flow.
        const float h=9.12f-.62f*(x+5.53f)+.20f*std::max(x-3.2f,0.f)+.19f*std::max(x-9.f,0.f);
        const float split=.59f*std::clamp((3.6f-x)/5.5f,0.f,1.f);
        const float bank=std::max(0.f,std::abs(z)-1.48f);
        const float d=std::abs(z)-split;
        return h+.21f*d*d+.14f*std::exp(-std::pow(z*4.2f,2.f))*std::clamp((3.f-x)/4.f,0.f,1.f)
            +1.30f*bank*bank+.055f*std::sin(x*2.5f)*std::cos(z*2.7f);
    }
    if(course==Course::RiftCrossing){
        // Twin runnels, a rounded true central rock ridge and a lower convergence fan.
        const float h=8.9f-.59f*(x+5.45f)+.16f*std::max(x-4.8f,0.f)+.20f*std::max(x-8.6f,0.f);
        const float span=std::clamp((x-1.25f)*1.1f,0.f,1.f)*std::clamp((8.8f-x)*.9f,0.f,1.f);
        const float ridge=(.33f-.28f*std::clamp((x-4.6f)*.8f,0.f,1.f))*span*std::exp(-std::pow(z*3.9f,2.f));
        const float bank=std::max(0.f,std::abs(z)-1.47f);
        const float crossover=-.16f*z*std::exp(-std::pow((x-6.1f)*.72f,2.f));
        return h+.07f*z*z+ridge+crossover+1.6f*bank*bank+.035f*std::sin(x*2.8f)*std::cos(z*3.f);
    }
    if(course==Course::BlackNeedle){
        const float h=8.95f-.70f*(x+5.5f)+.26f*std::max(x+.20f,0.f)+.24f*std::max(x-6.f,0.f)+.10f*std::max(x-11.f,0.f);
        const float center=.12f*std::sin((x+1.f)*.58f);
        const float d=z-center, bank=std::max(0.f,std::abs(d)-needleChannel(x));
        const float shelf=.26f*std::clamp((d-.52f)*1.8f,0.f,1.f);
        // High escape apron on the right; trough stays low through the rock throat.
        return h+.07f*d*d+1.7f*bank*bank+shelf+.065f*std::sin(2.0f*x)*std::cos(3.f*z);
    }
    if(isWhiteout(course)){
        const float center=.18f*std::sin(x*.8f);
        const float slope=5.05f-.43f*x;
        const float shelf=.23f*std::clamp((z-center-.42f)*2.6f,0.f,1.f);
        const float rollover=.19f*std::exp(-std::pow((x-5.6f)*2.4f,2.f));
        return slope+.13f*(z-center)*(z-center)+shelf+rollover+.035f*std::sin(x*3.f)*std::cos(z*4.f);
    }
    if(course==Course::RidgeChute){const float bank=std::clamp((z-.15f)*2.3f,0.f,1.f); return 2.72f-.31f*x+.095f*z*z+bank*.27f+.08f*std::sin(x*1.9f)*std::cos(z*2.8f)+.10f*std::exp(-std::pow((x-1.6f)*1.7f,2.f))*(1.f-bank);}
    return 1.69f-.34f*x+.20f*z*z+.065f*std::sin(x*3.f)*std::cos(z*4.f);
}
Scene makeScene(bool withBoard,Course course,Profile profile,bool shoulderStart,CrownStock stock, const CourseDraft& draft) {
    const bool ridge=course==Course::RidgeChute, whiteout=isWhiteout(course),xl=course==Course::WhiteoutXL,needle=course==Course::BlackNeedle,rift=course==Course::RiftCrossing,crown=course==Course::CrownBasin;
    const bool grand=course==Course::WhiteoutGrand;
    Scene s;
    s.boxMin={-3.05f,0,-1.50f}; s.boxMax={3.65f,4.5f,1.50f};
    s.substeps=12;s.matCount=ridge?5:4; if(ridge){s.boxMin={-3.72f,0,-1.94f};s.boxMax={6.7f,5.4f,1.94f};}
    if(grand){s.boxMin={-5.75f,0,-2.36f};s.boxMax={23.2f,15.5f,2.36f};s.matCount=8;}
    if(crown){s.boxMin={-5.75f,0,-2.36f};s.boxMax={16.0f,11.25f,2.36f};s.matCount=8;}
    if(rift){s.boxMin={-5.75f,0,-2.36f};s.boxMax={12.8f,11.25f,2.36f};s.matCount=7;}
    if(needle){s.boxMin={-5.75f,0,-2.36f};s.boxMax={15.4f,11.25f,2.36f};s.matCount=6;}
    if(whiteout){s.boxMin={-4.65f,0,-2.25f};s.boxMax={10.3f,8.4f,2.25f};s.matCount=6;}
    auto mat=[&](unsigned i,const char* name,float red,float green,float blue,float friction){
        auto& m=s.mat[i]; m.color[0]=red;m.color[1]=green;m.color[2]=blue;m.friction=friction;
        s.matName[i]=name;
    };
    mat(snow,"Powder",.89f,.96f,1,.12f);
    s.mat[snow].model=Model::Standard;s.mat[snow].rolling=.01f;
    mat(rock,"Slate",.29f,.39f,.46f,.35f);
    mat(gate,"Release gate",.39f,.64f,.73f,.1f);
    mat(board,"Rider",1,.43f,.12f,.4f);
    if(whiteout){mat(4,"Firm ice",.45f,.58f,.67f,.14f);mat(5,"Compact scree",.57f,.44f,.32f,.65f);}
    if(grand){mat(rock,"Grand shale",.29f,.37f,.43f,.44f);
        mat(4,"Traverse ice",.48f,.60f,.70f,.14f);mat(5,"Runout scree",.54f,.46f,.39f,.62f);
        mat(riftLower,"Middle blue powder",.62f,.84f,1,.12f);
        mat(crownGrit,"Lower golden powder",.92f,.82f,.60f,.18f);
        s.mat[riftLower].model=Model::Standard;s.mat[riftLower].rolling=.01f;
        s.mat[crownGrit].model=Model::Standard;s.mat[crownGrit].rolling=.02f;}
    if(crown){mat(rock,"Crown basalt",.24f,.31f,.37f,.44f);mat(4,"Ice shoulder",.48f,.60f,.70f,.14f);
        mat(5,"Runout scree",.54f,.46f,.39f,.62f);mat(riftLower,"East blue powder",.62f,.84f,1,.12f);
        mat(crownGrit,"Ochre ice debris",.83f,.65f,.40f,.34f);
        s.mat[riftLower].model=Model::Standard;s.mat[riftLower].rolling=.01f;
        s.mat[crownGrit].model=Model::Standard;s.mat[crownGrit].rolling=.04f;}
    if(rift){mat(rock,"Rift schist",.27f,.34f,.39f,.44f);mat(4,"Hard traverse shelf",.47f,.59f,.66f,.14f);mat(5,"Runout scree",.54f,.46f,.39f,.62f);
        mat(riftLower,"Lower blue powder",.62f,.84f,1,.12f);
        s.mat[riftLower].model=Model::Standard;s.mat[riftLower].rolling=.01f;}
    if(needle){mat(rock,"Black basalt",.20f,.24f,.29f,.44f);mat(4,"Ice escape shelf",.47f,.59f,.66f,.14f);mat(5,"Runout scree",.54f,.46f,.39f,.62f);}
    if(ridge) mat(4,"Firm shelf",.47f,.53f,.57f,.52f);
    const float gateX=draft.enabled?draft.gateX:grand?-3.1f:crown?-3.1f:rift?-3.1f:needle?-3.10f:whiteout?-1.9f:ridge?-1.42f:-1.02f, sx=draft.enabled?draft.launchX():(crown&&shoulderStart)?1.05f:courseStart(course), sz=draft.enabled?draft.launchZ():grand?(shoulderStart?1.54f:.02f):crown?(shoulderStart?-1.77f:-.27f):rift?-.57f:needle?.24f:whiteout?.55f:ridge?0.f:.79f;
    auto t=[&](float x,float z){return terrain(x,z,course)+draft.offset(x,z);};
    s.grips={{{gateX,t(gateX,0),0}},{{sx,t(sx,sz)+.11f,sz}}};
    if(grand){s.grips.push_back({{5.3f,t(5.3f,-.92f),-.92f}});s.grips.push_back({{13.65f,t(13.65f,.92f),.92f}});}
    if(rift)s.grips.push_back({{4.55f,t(4.55f,.92f),.92f}});
    if(crown&&draft.enabled&&draft.splitGate)s.grips.push_back({{gateX,t(gateX,0),0}});
    if(needle)s.grips.push_back({{4.55f,t(4.55f,-.86f),-.86f}});
    if(whiteout)s.grips.push_back({{3.6f,t(3.6f,-.65f),-.65f}});
    if(xl)s.grips.push_back({{7.30f,t(7.30f,.70f),.70f}});
    auto add=[&](float x,float y,float z,unsigned m,unsigned flags=0) {
        s.pos.push_back({x,y,z,r});s.vel.push_back({});
        s.phase.push_back(makePhase(m,flags,unsigned(s.pos.size())*331u));
    };
    // Dense immovable physical slope. Rounded rows create natural banked edges.
    if(grand){
        constexpr int length=414;
        for(int ix=0;ix<length;++ix)for(int iz=-30;iz<=30;++iz){
            float x=-5.53f+ix*pitch,z=iz*pitch;
            add(x,t(x,z),z,z>1.38f?4:(x>17.5f&&std::abs(z)>.85f?5:rock),kFlagPinned);
        }
        for(int iz=-30;iz<=30;++iz)for(int iy=1;iy<=16;++iy){
            float z=iz*pitch;add(-5.53f,t(-5.53f,z)+iy*pitch,z,rock,kFlagPinned);
        }
        for(int ix=0;ix<length;++ix)for(int side:{-1,1})for(int iy=1;iy<=5;++iy){
            float x=-5.53f+ix*pitch,z=side*30*pitch;add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);
        }
        // Full upper slab. The apron at positive Z remains an alternate dry line.
        for(int ix=0;ix<32;++ix)for(int iz=-23;iz<=5;++iz)for(int iy=1;iy<=14;++iy){
            const float x=-5.38f+ix*pitch,z=iz*pitch;add(x,t(x,z)+iy*pitch+.018f,z,snow);
        }
        for(int iz=-30;iz<=30;++iz)for(int iy=1;iy<=25;++iy){
            const float z=iz*pitch;add(gateX,t(gateX,z)+iy*pitch,z,gate,heldBy(0));
        }
        // Two staggered side reservoirs, real walls and separate material identities.
        // Later release is driven by measured advancing stock from the previous sector.
        auto pocket=[&](float first,float sill,int side,unsigned material,unsigned grip,int cols,int rows){
            for(int ix=0;ix<cols;++ix)for(int iz=5;iz<=24;++iz)for(int iy=1;iy<=rows;++iy){
                const float x=first+ix*pitch,z=side*iz*pitch;add(x,t(x,z)+iy*pitch+.018f,z,material);
            }
            for(float x=first-.12f;x<sill-.025f;x+=pitch)for(int iy=1;iy<=rows+4;++iy)
                for(float z:{side*.25f,side*1.79f})add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);
            for(int iz=4;iz<=26;++iz)for(int iy=1;iy<=rows+4;++iy){
                const float z=side*iz*pitch,x=first-.12f;add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);
            }
            for(int iz=4;iz<=26;++iz)for(int iy=1;iy<=rows+6;++iy){
                const float z=side*iz*pitch;add(sill,t(sill,z)+iy*pitch,z,gate,heldBy(grip));
            }
        };
        pocket(3.10f,5.30f,-1,riftLower,2,30,13);
        pocket(11.20f,13.65f,1,crownGrit,3,33,12);
    }else if(crown){
        // Distinct finite stocks on opposite sides share the real retractable
        // sill. Ochre grit is actual higher-friction mobile material in both slabs.
        for(int ix=0;ix<306;++ix)for(int iz=-30;iz<=30;++iz){
            float x=-5.53f+ix*pitch,z=iz*pitch;
            add(x,t(x,z),z,std::abs(z)>1.35f?4:(x>11.f&&std::abs(z)>.85f?5:rock),kFlagPinned);
        }
        for(int iz=-30;iz<=30;++iz)for(int iy=1;iy<=13;++iy){
            float z=iz*pitch;add(-5.53f,t(-5.53f,z)+iy*pitch,z,rock,kFlagPinned);
        }
        for(int ix=0;ix<306;++ix)for(int side:{-1,1})for(int iy=1;iy<=5;++iy){
            float x=-5.53f+ix*pitch,z=side*30*pitch;add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);
        }
        forEachCrownStockCell(stock.west,stock.east,draft,[&](CrownStockCell cell){
            unsigned m=cell.grit?crownGrit:(cell.west?snow:riftLower);
            add(cell.x,t(cell.x,cell.z)+cell.row*pitch+.018f,cell.z,m);
        });
        for(int iz=-30;iz<=30;++iz)for(int iy=1;iy<=24;++iy){
            float z=iz*pitch;add(gateX,t(gateX,z)+iy*pitch,z,gate,heldBy(draft.enabled&&draft.splitGate&&iz>=0?2:0));
        }
        // True pinned divide prevents east stock bypassing the held east sill.
        if(draft.enabled&&draft.splitGate)
            for(float x=gateX-pitch;x>-5.53f+.035f;x-=pitch)for(int iy=1;iy<=24;++iy)
                add(x,t(x,0)+iy*pitch,0,rock,kFlagPinned);
        if(draft.enabled&&draft.finishEnabled)
            for(int side:{-1,1})for(int ix=-1;ix<=1;++ix)for(int iz=0;iz<=2;++iz)
                for(int iy=1;iy<=5;++iy){
                    const float x=CourseDraft::finishPlane+ix*pitch;
                    const float z=draft.finishZ+side*(draft.finishHalfWidth+.035f+iz*pitch);
                    add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);
                }
        if(draft.enabled)for(int hazard=0;hazard<2;++hazard)for(int ix=-2;ix<=2;++ix)for(int iz=-3;iz<=3;++iz)
            for(unsigned iy=1;iy<=(hazard?draft.hazard2Rows:draft.hazardRows);++iy){
                float x=(hazard?draft.hazard2X:draft.hazardX)+ix*pitch,z=(hazard?draft.hazard2Z:draft.hazardZ)+iz*pitch;
                add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);
            }
    }else if(rift){
        // Upper left and lower right stocks are separately identified solver materials
        // with identical powder laws. Second gate uses the upper white stock ONLY.
        for(int ix=0;ix<264;++ix)for(int iz=-30;iz<=30;++iz){
            float x=-5.53f+ix*pitch,z=iz*pitch;
            add(x,t(x,z),z,z>1.25f?4:(x>8.f&&z<-.9f?5:rock),kFlagPinned);
        }
        for(int iz=-30;iz<=30;++iz)for(int iy=1;iy<=13;++iy){
            float z=iz*pitch;add(-5.53f,t(-5.53f,z)+iy*pitch,z,rock,kFlagPinned);
        }
        for(int ix=0;ix<264;++ix)for(int side:{-1,1})for(int iy=1;iy<=5;++iy){
            float x=-5.53f+ix*pitch,z=side*30*pitch;add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);
        }
        for(int ix=0;ix<32;++ix)for(int iz=-23;iz<=-1;++iz)for(int iy=1;iy<=12;++iy){
            float x=-5.38f+ix*pitch,z=iz*pitch;add(x,t(x,z)+iy*pitch+.018f,z,snow);
        }
        for(int iz=-30;iz<=30;++iz)for(int iy=1;iy<=24;++iy){
            float z=iz*pitch;add(gateX,t(gateX,z)+iy*pitch,z,gate,heldBy(0));
        }
        // Lower right pocket. A true central ridge separates the incoming and receiving lines;
        // the outer high shelf remains a dry alternative to crossing toward the blue surge.
        for(int ix=0;ix<26;++ix)for(int iz=5;iz<=24;++iz)for(int iy=1;iy<=11;++iy){
            float x=2.60f+ix*pitch,z=iz*pitch;add(x,t(x,z)+iy*pitch+.018f,z,riftLower);
        }
        for(int ix=0;ix<28;++ix)for(int iy=1;iy<=12;++iy){
            float x=2.50f+ix*pitch;for(float z:{.25f,1.79f})add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);
        }
        for(int iz=4;iz<=26;++iz)for(int iy=1;iy<=12;++iy){
            float z=iz*pitch;add(2.50f,t(2.50f,z)+iy*pitch,z,rock,kFlagPinned);
        }
        for(int iz=4;iz<=26;++iz)for(int iy=1;iy<=17;++iy){
            float z=iz*pitch;add(4.55f,t(4.55f,z)+iy*pitch,z,gate,heldBy(2));
        }
    }else if(needle){
        // Grain bed and retaining banks are native contacts, not a heightfield-only backdrop.
        for(int ix=0;ix<300;++ix)for(int iz=-30;iz<=30;++iz){
            float x=-5.53f+ix*pitch,z=iz*pitch;
            unsigned m=z>.67f?4:(x>8.f&&z<-.7f?5:rock);
            add(x,t(x,z),z,m,kFlagPinned);
        }
        for(int iz=-30;iz<=30;++iz)for(int iy=1;iy<=13;++iy){
            float z=iz*pitch;add(-5.53f,t(-5.53f,z)+iy*pitch,z,rock,kFlagPinned);
        }
        for(int ix=0;ix<300;++ix)for(int side:{-1,1})for(int iy=1;iy<=5;++iy){
            float x=-5.53f+ix*pitch,z=side*30*pitch;
            add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);
        }
        // Dark side ridges make the throat physically narrower without closing the path.
        // Crest gradually rises out of the native bed, leaving an outer escape shelf.
        for(int ix=0;ix<55;++ix){
            float x=2.7f+ix*pitch;
            const int height=std::max(0,int(5.f*std::sin(3.14159265f*ix/54.f)));
            for(int iy=1;iy<=height;++iy)for(float z:{-1.55f,1.46f})
                add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);
        }
        // Upper slab held at start. Gravity and native contact alone drive released powder.
        for(int ix=0;ix<32;++ix)for(int iz=-23;iz<=7;++iz)for(int iy=1;iy<=12;++iy){
            float x=-5.38f+ix*pitch,z=iz*pitch;add(x,t(x,z)+iy*pitch+.018f,z,snow);
        }
        for(int iz=-30;iz<=30;++iz)for(int iy=1;iy<=24;++iy){
            float z=iz*pitch;add(gateX,t(gateX,z)+iy*pitch,z,gate,heldBy(0));
        }
        // Secondary cornice opens only once actual moving upstream grains reach its sensor.
        for(int ix=0;ix<26;++ix)for(int iz=-19;iz<=-5;++iz)for(int iy=1;iy<=11;++iy){
            float x=2.60f+ix*pitch,z=iz*pitch;add(x,t(x,z)+iy*pitch+.018f,z,snow);
        }
        for(int ix=0;ix<28;++ix)for(int iy=1;iy<=12;++iy){
            float x=2.50f+ix*pitch;for(float z:{-1.39f,-.28f})
                add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);
        }
        for(int iz=-21;iz<=-4;++iz)for(int iy=1;iy<=11;++iy){
            float z=iz*pitch;add(2.50f,t(2.50f,z)+iy*pitch,z,rock,kFlagPinned);
        }
        for(int iz=-21;iz<=-4;++iz)for(int iy=1;iy<=17;++iy){
            float z=iz*pitch;add(4.55f,t(4.55f,z)+iy*pitch,z,gate,heldBy(2));
        }
    }else if(whiteout){
        // Long bank, hard ice on the high line, compact scree on the outer apron.
        for(int ix=0;ix<212;++ix)for(int iz=-29;iz<=29;++iz){
            float x=-4.42f+ix*pitch,z=iz*pitch;
            unsigned m=z>.60f?4:z<-.98f?5:rock;
            add(x,t(x,z),z,m,kFlagPinned);
        }
        for(int iz=-29;iz<=29;++iz)for(int iy=1;iy<=8;++iy){float z=iz*pitch;add(-4.42f,t(-4.42f,z)+iy*pitch,z,rock,kFlagPinned);}
        for(int ix=0;ix<212;++ix)for(int side:{-1,1})for(int iy=1;iy<=4;++iy){float x=-4.42f+ix*pitch,z=side*29*pitch;add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);}
        for(int ix=0;ix<33;++ix)for(int iz=-18;iz<=4;++iz)for(int iy=1;iy<=(xl?12:7);++iy){float x=-4.28f+ix*pitch,z=iz*pitch;add(x,t(x,z)+iy*pitch+.018f,z,snow);}
        for(int iz=-22;iz<=8;++iz)for(int iy=1;iy<=(xl?16:11);++iy){float z=iz*pitch;add(gateX,t(gateX,z)+iy*pitch,z,gate,heldBy(0));}
        // A separate physical cornice in the lower chute, released by passing the upper threshold.
        for(int ix=0;ix<24;++ix)for(int iz=-16;iz<=-4;++iz)for(int iy=1;iy<=(xl?11:6);++iy){float x=1.91f+ix*pitch,z=iz*pitch;add(x,t(x,z)+iy*pitch+.018f,z,snow);}
        for(int ix=0;ix<28;++ix)for(int iy=1;iy<=7;++iy){float x=1.78f+ix*pitch;add(x,t(x,-1.23f)+iy*pitch,-1.23f,rock,kFlagPinned);add(x,t(x,-.20f)+iy*pitch,-.20f,rock,kFlagPinned);}
        for(int iz=-18;iz<=-3;++iz)for(int iy=1;iy<=(xl?15:10);++iy){float z=iz*pitch;add(3.6f,t(3.6f,z)+iy*pitch,z,gate,heldBy(2));}
        for(int iz=-18;iz<=-3;++iz)for(int iy=1;iy<=7;++iy){float z=iz*pitch;add(1.78f,t(1.78f,z)+iy*pitch,z,rock,kFlagPinned);}
        if(xl){
            // Third stock rests behind physical curtains on the high-side apron.
            // Do not count it in the upstream trigger: it begins beyond x=5.6.
            for(int ix=0;ix<22;++ix)for(int iz=8;iz<=21;++iz)for(int iy=1;iy<=10;++iy){
                float x=5.72f+ix*pitch,z=iz*pitch;add(x,t(x,z)+iy*pitch+.018f,z,snow);
            }
            for(int ix=0;ix<25;++ix)for(int iy=1;iy<=12;++iy){
                float x=5.58f+ix*pitch;for(float z:{.45f,1.57f})add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);
            }
            for(int iz=6;iz<=23;++iz)for(int iy=1;iy<=12;++iy){float z=iz*pitch;add(5.58f,t(5.58f,z)+iy*pitch,z,rock,kFlagPinned);}
            for(int iz=6;iz<=23;++iz)for(int iy=1;iy<=14;++iy){float z=iz*pitch;add(7.30f,t(7.30f,z)+iy*pitch,z,gate,heldBy(3));}
        }
    }else if(ridge){
        for(int ix=0;ix<145;++ix)for(int iz=-25;iz<=25;++iz){float x=-3.5f+ix*pitch,z=iz*pitch;add(x,t(x,z),z,z>.53f?4:rock,kFlagPinned);}
        for(int iz=-25;iz<=25;++iz)for(int iy=1;iy<=8;++iy){float z=iz*pitch;add(-3.5f,t(-3.5f,z)+iy*pitch,z,rock,kFlagPinned);}
        for(int ix=0;ix<145;++ix)for(int side:{-1,1})for(int iy=1;iy<=3;++iy){float x=-3.5f+ix*pitch,z=side*25*pitch;add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);}
        // Staggered physical rock noses divide riding lines without blocking the shelf.
        for(int ix=0;ix<7;++ix)for(int iz=-3;iz<=3;++iz)for(int iy=1;iy<=2;++iy)if((ix-3)*(ix-3)+iz*iz+iy*iy<13){float x=2.15f+ix*pitch,z=-1.20f+iz*pitch;add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);}
        for(int ix=0;ix<7;++ix)for(int iz=-3;iz<=3;++iz)for(int iy=1;iy<=3;++iy)if((ix-3)*(ix-3)+iz*iz+iy*iy<15){float x=4.3f+ix*pitch,z=1.24f+iz*pitch;add(x,t(x,z)+iy*pitch,z,rock,kFlagPinned);}
        for(int ix=0;ix<27;++ix)for(int iz=-18;iz<=0;++iz)for(int iy=1;iy<=6;++iy){float x=-3.36f+ix*pitch,z=iz*pitch;add(x,t(x,z)+iy*pitch+.015f,z,snow);}
        for(int iz=-20;iz<=4;++iz)for(int iy=1;iy<=9;++iy){float z=iz*pitch;add(gateX,t(gateX,z)+iy*pitch,z,gate,heldBy(0));}
    }else{
    for(int ix=0;ix<95;ix++)for(int iz=-20;iz<=20;iz++){
        float x=-2.90f+ix*pitch,z=iz*pitch;
        add(x,terrain(x,z),z,rock,kFlagPinned);
    }
    // Retaining shelf at the uphill lip. Side berms have actual pinned contacts,
    // keeping the released sheet on the mountain instead of falling off the mesh.
    for(int iz=-20;iz<=20;iz++)for(int iy=1;iy<=9;iy++){
        float x=-2.90f,z=iz*pitch;
        add(x,terrain(x,z)+iy*pitch,z,rock,kFlagPinned);
    }
    for(int ix=0;ix<95;ix++)for(int side : {-1,1})for(int iy=1;iy<=3;iy++){
        float x=-2.90f+ix*pitch,z=side*20*pitch;
        add(x,terrain(x,z)+iy*pitch,z,rock,kFlagPinned);
    }
    // Side outcrop in the lower bowl; a narrow passage remains on either side.
    for(int ix=0;ix<9;ix++)for(int iz=-3;iz<=3;iz++)for(int iy=1;iy<=3;iy++){
        float x=.55f+ix*pitch,z=iz*pitch;
        if((ix-4)*(ix-4)+iz*iz+iy*iy<22) add(x,terrain(x,z)+iy*pitch,z,rock,kFlagPinned);
    }
    // Powder above a real retracting gate. No initial velocity or scripted release.
    for(int ix=0;ix<24;ix++)for(int iz=-9;iz<=9;iz++)for(int iy=1;iy<7;iy++){
        float x=-2.78f+ix*pitch,z=iz*pitch;
        if(iy>5&&std::abs(iz)>5) continue;
        add(x,terrain(x,z)+iy*pitch+.015f,z,snow);
    }
    for(int iz=-11;iz<=11;iz++)for(int iy=1;iy<=9;iy++){
        float z=iz*pitch; add(-1.02f,terrain(-1.02f,z)+iy*pitch,z,gate,heldBy(0));
    }
    }
    // Thin multi-grain board: physical contact against powder, controlled grip.
    const auto p=s.grips[1].center;
    if(withBoard){
        const bool skim=profile==Profile::Skimmer,twin=profile==Profile::TwinRunner,sled=profile==Profile::DeepSled;
        const int halfLength=skim||sled?3:4,halfWidth=skim?1:sled?4:2;
        for(int ix=-halfLength;ix<=halfLength;ix++)for(int iz=-halfWidth;iz<=halfWidth;iz++){
            if(twin&&std::abs(iz)!=2)continue;
            const bool tip=(skim&&std::abs(ix)==3)||(twin&&std::abs(ix)==4)||(sled&&std::abs(ix)==3);
            const float railRise=sled&&std::abs(iz)==4?.025f:0.f;
            add(p.x+ix*pitch,p.y-(grand?.53f:crown?.62f:rift?.59f:needle?.70f:whiteout?.43f:ridge?.31f:.34f)*ix*pitch+(tip?.04f:0.f)+railRise,p.z+iz*pitch,board,heldBy(1));
        }
    }
    return s;
}
Ride::Ride(bool withBoard,bool feedback,Course course,Profile profile,bool shoulderStart,CrownStock stock,CourseDraft draft):course_(course),profile_(profile),stock_{std::min(18u,stock.west),std::min(18u,stock.east)},draft_(draft.enabled&&draft.valid()&&course==Course::CrownBasin?draft:CourseDraft{}),scene_(makeScene(withBoard,course,profile,shoulderStart,draft_.enabled?CrownStock{draft_.west,draft_.east}:stock_,draft_)),feedback_(feedback),withBoard_(withBoard),shoulderStart_(shoulderStart) {
    if(draft_.enabled)stock_={draft_.west,draft_.east};
    for(auto phase:scene_.phase)authoredPinned_+=(phase&kFlagPinned)!=0;
    sim_.load(scene_,true);
    reset();
}
void Ride::selectProfile(Profile profile){
    if(profile_!=profile&&(profile_==Profile::Skimmer||profile==Profile::Skimmer||broadFootprint(profile_)||broadFootprint(profile))){
        scene_=makeScene(withBoard_,course_,profile,shoulderStart_,stock_,draft_);
        authoredPinned_=0;for(auto phase:scene_.phase)authoredPinned_+=(phase&kFlagPinned)!=0;
        sim_.load(scene_,true);
    }
    profile_=profile;reset();
}
bool Ride::setCrownStock(CrownStock stock){
    if(course_!=Course::CrownBasin||f_.result!=Result::Ready||stock.west>18||stock.east>18)return false;
    if(stock.west==stock_.west&&stock.east==stock_.east)return true;
    stock_=stock;if(draft_.enabled){draft_.west=stock.west;draft_.east=stock.east;}scene_=makeScene(withBoard_,course_,profile_,shoulderStart_,stock_,draft_);
    authoredPinned_=0;for(auto phase:scene_.phase)authoredPinned_+=(phase&kFlagPinned)!=0;
    sim_.load(scene_,true);reset();return true;
}
float Ride::ground(float x,float z) const {return terrain(x,z,course_)+draft_.offset(x,z);}
bool Ride::setDraft(CourseDraft draft){
    if(course_!=Course::CrownBasin||f_.result!=Result::Ready||!draft.enabled||!draft.valid())return false;
    draft_=draft;stock_={draft.west,draft.east};
    scene_=makeScene(withBoard_,course_,profile_,shoulderStart_,stock_,draft_);
    authoredPinned_=0;for(auto phase:scene_.phase)authoredPinned_+=(phase&kFlagPinned)!=0;
    sim_.load(scene_,true);reset();return true;
}
void Ride::reset(){
    sim_.reset(); f_={};carve_={};f_.board=scene_.grips[1].center;
    sim_.snapshot(particles_,true);
    startMean_=0;unsigned n=0;
    for(auto& p:particles_)if(powderMaterial(p.material)){startMean_+=p.position.x;++n;}
    startMean_/=std::max(1u,n);sample();
}
void Ride::drop(){if(f_.result==Result::Ready)f_.result=Result::Riding;}
void Ride::sample(){
    f_.snowCount=f_.snowPast=f_.movingPowder=f_.triggerStock=0;float total=0,vx=0,vz=0;unsigned near=0;
    f_.sampledTotal=unsigned(particles_.size());f_.authoredPinned=authoredPinned_;f_.authoredFree=unsigned(scene_.pos.size())-authoredPinned_;
    std::vector<float> supports; SupportVelocity supportVelocity;
    f_.leftSupport=f_.rightSupport=0;f_.upperMovingSupport=f_.lowerMovingSupport=f_.gritMovingSupport=0;f_.supportGrip=1.f;
    const bool broad=broadFootprint(profile_);
    const float ground=this->ground(f_.board.x,f_.board.z);
    for(const auto& p:particles_)if(powderMaterial(p.material)) {
        ++f_.snowCount;f_.movingPowder+=p.velocity.x*p.velocity.x+p.velocity.y*p.velocity.y+p.velocity.z*p.velocity.z>.25f;total+=p.position.x;f_.snowPast+=p.position.x>((course_==Course::WhiteoutGrand||course_==Course::RiftCrossing||course_==Course::CrownBasin)?-2.85f:course_==Course::BlackNeedle?-2.85f:isWhiteout(course_)?-1.68f:course_==Course::RidgeChute?-1.20f:-.8f);
        if(course_==Course::CrownBasin&&draft_.westTrigger(p.material==snow,p.position.x,p.velocity.x))++f_.triggerStock;
        if(course_==Course::WhiteoutGrand && p.velocity.x>.5f){
            if(!f_.secondRelease&&p.material==snow&&p.position.x>1.8f&&p.position.x<2.55f)++f_.triggerStock;
            if(f_.secondRelease&&!f_.thirdRelease&&p.material==riftLower&&p.position.x>9.65f&&p.position.x<10.4f)++f_.triggerStock;
        }
        if(course_==Course::RiftCrossing && p.material==snow && p.position.x>1.45f && p.position.x<2.15f && p.velocity.x>.5f) ++f_.triggerStock;
        if(course_==Course::BlackNeedle && p.position.x>1.70f && p.position.x<2.35f && p.velocity.x>.5f) ++f_.triggerStock;
        if(course_==Course::WhiteoutXL && p.position.x>4.05f && p.position.x<4.75f && p.velocity.x>.5f) ++f_.triggerStock;
        const float dx=p.position.x-f_.board.x,dz=p.position.z-f_.board.z;
        const int wing=broad&&std::abs(dx)<.49f&&std::abs(dz)<.49f?footprintWing(profile_,dx,dz,f_.heading):0;
        if((broad?wing!=0:std::abs(dx)<.31f&&std::abs(dz)<.23f)&&
           std::abs(p.position.y-f_.board.y)<.29f) {
            ++near;vx+=p.velocity.x;vz+=p.velocity.z;
        }
        auto supportObserved=[&](float height){
            supports.push_back(height); supportVelocity.add(p.velocity.x,p.velocity.z);
            if((course_==Course::WhiteoutGrand||course_==Course::RiftCrossing||course_==Course::CrownBasin) && p.velocity.x>.5f){
                if(p.material==snow)++f_.upperMovingSupport;else if(p.material==riftLower) ++f_.lowerMovingSupport;else ++f_.gritMovingSupport;
            }
        };
        if(broad){
            if(wing){
                const float base=this->ground(p.position.x,p.position.z);
                if(p.position.y>=base-.035f&&p.position.y<=f_.board.y+.13f){
                    supportObserved(p.position.y+p.radius-base);
                    if(wing<0)++f_.leftSupport;else ++f_.rightSupport;
                }
            }
        }else if(std::abs(p.position.x-f_.board.x)<.22f && std::abs(p.position.z-f_.board.z)<.15f &&
           p.position.y>=ground-.035f && p.position.y<=f_.board.y+.13f)
            supportObserved(p.position.y+p.radius-ground);
    }
    f_.snowTravel=total/std::max(1u,f_.snowCount)-startMean_;
    f_.localSnow=float(near);
    f_.flow=near?vx/near:0;f_.drift=near?vz/near:0;
    f_.supportFlow=supportVelocity.meanX();f_.supportDrift=supportVelocity.meanZ();f_.carrierSamples=supportVelocity.count;
    // Use a bounded upper quartile, not a single stray ballistic grain.
    f_.support=0;f_.supportSamples=unsigned(supports.size());
    if(profile_==Profile::TwinRunner)f_.supportGrip=runnerGrip(f_.leftSupport,f_.rightSupport);
    if(supports.size()>=6){
        auto q=supports.begin()+3*supports.size()/4;
        std::nth_element(supports.begin(),q,supports.end());
        f_.support=std::clamp(*q,0.f,.32f);
    }
}
void Ride::advance(Input input){
    if(f_.result==Result::Finished||f_.result==Result::Wipeout||f_.result==Result::MissedFinish)return;
    SimParams p;
    p.boxMin=scene_.boxMin;p.boxMax=scene_.boxMax;p.dt=1.f/(60*scene_.substeps);
    p.reproducible=true;p.sleeping=false;
    p.gripCount=int(scene_.grips.size());std::copy(scene_.grips.begin(),scene_.grips.end(),p.grips);
    if(f_.result==Result::Riding){
        const Vec3 before=f_.board;
        ++f_.ticks;const float dt=1.f/60;
        input.steer=std::clamp(input.steer,-1.f,1.f);
        const bool whiteout=isWhiteout(course_),needle=course_==Course::BlackNeedle,rift=course_==Course::RiftCrossing,crown=course_==Course::CrownBasin,skim=profile_==Profile::Skimmer;
        const bool grand=course_==Course::WhiteoutGrand;
        const bool scree=(grand&&f_.board.x>17.5f&&std::abs(f_.board.z)>.85f)||(crown&&f_.board.x>11.f&&std::abs(f_.board.z)>.85f)||(whiteout&&f_.board.z<-.98f)||(needle&&f_.board.x>8.f&&f_.board.z<-.7f)||(rift&&f_.board.x>8.f&&f_.board.z<-.9f), ice=(grand&&f_.board.z>1.38f)||(crown&&std::abs(f_.board.z)>1.35f)||(whiteout&&f_.board.z>.60f)||(needle&&f_.board.z>.67f)||(rift&&f_.board.z>1.47f);
        const float powder=feedback_?std::min(f_.localSnow/80.f,1.f):0.f;
        f_.edge=f_.airborne?.15f:(ice?.68f:scree?1.05f:1.f)-.42f*powder;
        const float flowBoost=feedback_&&!f_.airborne?std::clamp(f_.flow-f_.speed,-1.5f,2.5f)*powder*.65f:0.f;
        // Real banked topography plus grain readback; still a capped kinematic approximation.
        const float grade=(ground(f_.board.x-.025f,f_.board.z)-ground(f_.board.x+.025f,f_.board.z))/.05f;
        if(input.hop&&!f_.airborne){f_.airborne=true;f_.vertical=skim?3.0f:2.2f;++f_.hops;}
        const float gradeZ=(ground(f_.board.x,f_.board.z-.025f)-ground(f_.board.x,f_.board.z+.025f))/.05f;
        f_.braced=profile_!=Profile::Reference&&!f_.airborne&&input.brace;
        if(profile_==Profile::Reference){
        f_.speed=std::clamp(f_.speed+dt*(std::clamp((whiteout?3.7f:2.65f)+grade*1.3f,1.8f,whiteout?4.8f:3.8f)-(scree?1.1f:0.f)-.45f*f_.speed-1.55f*powder+flowBoost-(input.brake&&!f_.airborne?5.f:0.f)-.75f*std::abs(input.steer)*f_.edge),0.f,whiteout?5.3f:3.4f);
        f_.lateral+=dt*(input.steer*3.2f*f_.edge-f_.lateral*(f_.airborne?1.1f:3.f)+(feedback_&&!f_.airborne?f_.drift*powder*.75f:0.f));
        }else{
            const float bite=((ice?.68f:scree?1.05f:1.f)-.42f*powder)*(feedback_&&profile_==Profile::TwinRunner?f_.supportGrip:1.f);
            const CarveSurface surface{!f_.airborne,grade,gradeZ,powder,
                feedback_?f_.supportFlow:0.f,feedback_?f_.supportDrift:0.f,bite,
                feedback_?f_.carrierSamples:0u};
            carve_=advanceCarve(carve_,surface,{input.steer,input.brake,input.flat,input.straighten,input.brace},tuningFor(profile_));
            // Integrate world velocity once; yaw is independent of the camera.
            f_.speed=carve_.x;f_.lateral=carve_.z;f_.heading=carve_.heading;
            f_.slip=carve_.slip;f_.carrierX=carve_.carrierX;f_.carrierZ=carve_.carrierZ;
            f_.edge=f_.airborne?.15f:(input.flat&&!f_.braced?.12f:bite);
            // Rotate the actual held-grain board around approximate slope normal.
            // Its initial plate shape already contains the course's downhill tilt.
            const float inv=1.f/std::sqrt(1.f+grade*grade+gradeZ*gradeZ);
            const float swing=std::sin(-f_.heading*.5f)*inv;
            p.grips[1].rotation={grade*swing,swing,gradeZ*swing,std::cos(f_.heading*.5f)};
        }
        f_.planarSpeed=std::hypot(f_.speed,f_.lateral);
        f_.board.x+=dt*f_.speed;
        f_.board.z+=dt*f_.lateral;
        float rest=ground(f_.board.x,f_.board.z)+.11f+(feedback_?.65f*f_.support:0.f);
        if(skim||broadFootprint(profile_)){
            // Candidate-position support from the last actual native snapshot, not the old board position.
            // Require a coherent local bed, use robust height and mean vertical motion of its top half.
            const float ground=this->ground(f_.board.x,f_.board.z);
            std::vector<std::pair<float,float>> bed;
            if(feedback_)for(const auto& grain:particles_)if(powderMaterial(grain.material)){
                const bool broad=broadFootprint(profile_);
                const float dx=grain.position.x-f_.board.x,dz=grain.position.z-f_.board.z;
                const bool under=broad?std::abs(dx)<.49f&&std::abs(dz)<.49f&&footprintWing(profile_,dx,dz,f_.heading)!=0:
                    std::abs(dx)<.19f&&std::abs(dz)<.13f;
                if(!under)continue;
                const float base=broad?this->ground(grain.position.x,grain.position.z):ground;
                if(grain.position.y>=base-.035f&&grain.position.y<=f_.board.y+.07f)
                    bed.emplace_back(grain.position.y+grain.radius-base,grain.velocity.y);
            }
            float lift=0,bedVy=0;f_.landingSamples=unsigned(bed.size());
            if(bed.size()>=6){
                std::sort(bed.begin(),bed.end());
                lift=std::clamp(bed[bed.size()*3/4].first,0.f,.32f);
                for(size_t i=bed.size()/2;i<bed.size();++i)bedVy+=bed[i].second;
                bedVy=std::clamp(bedVy/float(bed.size()-bed.size()/2),-3.f,3.f);
            }
            rest=ground+.11f+.65f*lift;f_.contactHeight=rest;
            const float surfaceVy=-grade*f_.speed-gradeZ*f_.lateral+.65f*bedVy;
            if(!f_.airborne&&f_.board.y-rest>.10f){f_.airborne=true;f_.vertical=surfaceVy;++f_.unplannedAir;}
            if(f_.airborne){
                f_.vertical-=dt*8.5f;f_.board.y+=dt*f_.vertical;
                if(f_.vertical<=surfaceVy&&f_.board.y<=rest){
                    f_.landingClosing=std::max(0.f,surfaceVy-f_.vertical);
                    // Relative native local flow, not a fictitious acceleration while airborne.
                    const float confidence=bed.size()>=6?powder*.85f:0.f;
                    const float rx=f_.speed-f_.flow*confidence,rz=f_.lateral-f_.drift*confidence;
                    f_.landingSlip=-std::sin(f_.heading)*rx+std::cos(f_.heading)*rz;
                    f_.airborne=false;f_.vertical=0;f_.board.y=rest;
                    if(skim&&skimmerHardLanding(f_.landingClosing,f_.landingSlip)){++f_.hardLandings;f_.result=Result::Wipeout;f_.lossCause=LossCause::HardLanding;}
                    else ++f_.landings;
                }
            }else{f_.vertical=0;f_.board.y+=std::clamp(rest-f_.board.y,-.04f,.04f);}
        }else if(f_.airborne){
            f_.vertical-=dt*8.5f;
            f_.board.y+=dt*f_.vertical;
            if(f_.vertical<=0&&f_.board.y<=rest){f_.airborne=false;f_.vertical=0;f_.board.y=rest;++f_.landings;}
        }else{f_.vertical=0; f_.board.y+=std::clamp(rest-f_.board.y,-.04f,.04f);}
        f_.score+=profile_==Profile::Reference?dt*f_.speed*(1.f+.5f*std::abs(input.steer)):dt*f_.planarSpeed;
        p.grips[0].center.y+=std::min((grand||needle||rift||crown)?2.00f:1.25f,f_.ticks*.035f);
        p.grips[1].center=f_.board;
        if(crown&&draft_.enabled&&draft_.splitGate){
            f_.secondRelease=draft_.eastRelease(f_.secondRelease,f_.ticks,f_.triggerStock);
            if(f_.secondRelease)p.grips[2].center.y+=std::min(2.f,(f_.ticks-f_.secondRelease)*.035f);
        }
        if(grand){
            if(!f_.secondRelease&&f_.triggerStock>=40)f_.secondRelease=f_.ticks;
            else if(f_.secondRelease&&!f_.thirdRelease&&f_.triggerStock>=40)f_.thirdRelease=f_.ticks;
            if(f_.secondRelease)p.grips[2].center.y+=std::min(2.f,(f_.ticks-f_.secondRelease)*.035f);
            if(f_.thirdRelease)p.grips[3].center.y+=std::min(2.f,(f_.ticks-f_.thirdRelease)*.035f);
        }
        if(needle||rift){
            // Measured material, not board position, time, or a pre-scripted outcome.
            if(!f_.secondRelease&&f_.triggerStock>=40)f_.secondRelease=f_.ticks;
            if(f_.secondRelease)p.grips[2].center.y+=std::min(1.65f,(f_.ticks-f_.secondRelease)*.04f);
        }
        if(whiteout){
            if(!f_.secondRelease&&f_.board.x>.35f)f_.secondRelease=f_.ticks;
            if(f_.secondRelease)p.grips[2].center.y+=std::min(course_==Course::WhiteoutXL?1.65f:1.50f,(f_.ticks-f_.secondRelease)*.04f);
            if(course_==Course::WhiteoutXL){
                if(!f_.thirdRelease && f_.secondRelease && f_.triggerStock>=40)f_.thirdRelease=f_.ticks;
                if(f_.thirdRelease)p.grips[3].center.y+=std::min(1.65f,(f_.ticks-f_.thirdRelease)*.04f);
            }
        }
        const bool hitRock=(profile_==Profile::Reference?f_.speed:f_.planarSpeed)>1.2f&&
            rockImpact(particles_,f_.board,rock,[&](float x,float z){return ground(x,z);});
        if(f_.result!=Result::Wipeout){
            if(std::abs(f_.board.z)>courseWidth(course_)){f_.result=Result::Wipeout;f_.lossCause=LossCause::SideBoundary;}
            else if(hitRock){f_.result=Result::Wipeout;f_.lossCause=LossCause::RockImpact;}
            else if(profile_!=Profile::Reference&&f_.board.x<scene_.boxMin.x+.20f){f_.result=Result::Wipeout;f_.lossCause=LossCause::UphillBoundary;}
        }
        if(f_.result!=Result::Wipeout&&f_.board.x>=courseFinish(course_)){
            if(crown&&draft_.enabled&&draft_.finishEnabled){
                if(draft_.finishCrossing(before.x,before.z,f_.board.x,f_.board.z,f_.finishCrossingZ))
                    {f_.result=draft_.finishContains(f_.finishCrossingZ)?Result::Finished:Result::MissedFinish;
                    if(f_.result==Result::MissedFinish)f_.lossCause=LossCause::FinishAperture;}
            }else f_.result=Result::Finished;
        }
    }
    std::copy_n(scene_.mat,kMaxMaterials,p.mat);
    using clock=std::chrono::steady_clock;
    auto now=clock::now();
    auto ms=[&]{const auto next=clock::now();const float elapsed=std::chrono::duration<float,std::milli>(next-now).count();now=next;return elapsed;};
    sim_.step(p,scene_.substeps);
    f_.stepCallMs=ms();
    sim_.snapshot(particles_,true);
    f_.snapshotMs=ms();
    sample();
    f_.sampleMs=ms();
    const auto stats=sim_.stats(); // solver readout is lagged, not this exact tick
    f_.solverAwake=stats.awake;f_.solverGpuMs=stats.gpuMs;
    f_.solverSubsteps=unsigned(std::max(0,stats.gpuSubsteps));
    f_.solverStatsAvailable=stats.gpuSubsteps>0;
}
}
