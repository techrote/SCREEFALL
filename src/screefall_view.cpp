#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <charconv>
#include <limits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <sstream>
#include <vector>
#include "screefall_footprint.h"
#include "screefall_stamp.h"
#include "screefall.h"
#include "screefall_passport.h"
#include "screefall_retry_trail.h"
#include "screefall_ride_hud.h"
#include "screefall_grand_transfer.h"
#include "fatal.h"
namespace {
using screefall::Result;
using screefall::Course;
using screefall::Profile;
enum class Camera { Overview, Rider, Plan };
// Sample the exact device-independent GDI ellipse footprint, not a geometric approximation.
static bool ellipseMask(int r,std::vector<screefall::StampSpan>& spans) {
 const int side=2*r+1;
 BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=side;bi.bmiHeader.biHeight=-side;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
 auto dc=CreateCompatibleDC(nullptr);void* bits=nullptr;
 auto bmp=dc?CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0):nullptr;
 if(!dc||!bmp||!bits){if(bmp)DeleteObject(bmp);if(dc)DeleteDC(dc);return false;}
 auto old=SelectObject(dc,bmp);std::memset(bits,0,size_t(side)*side*4);
 auto pen=SelectObject(dc,GetStockObject(NULL_PEN));auto brush=SelectObject(dc,GetStockObject(WHITE_BRUSH));
 const bool ok=Ellipse(dc,0,0,side,side)!=FALSE;GdiFlush();
 const auto* pix=static_cast<const uint32_t*>(bits);
 for(int y=0;y<side;++y)for(int x=0;x<side;){
  if(!pix[y*side+x]){++x;continue;}
  int x0=x;while(x<side&&pix[y*side+x])++x;
  spans.push_back({y-r,x0-r,x-r});
 }
 SelectObject(dc,brush);SelectObject(dc,pen);SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
 return ok&&!spans.empty();
}
struct View {
 std::unique_ptr<screefall::Ride> ride;
 bool left=false,right=false,brake=false,hop=false,paused=false,flat=false,straighten=false,brace=false;
 Camera camera=Camera::Overview;
 screefall::RetryTrail retryTrail;
 screefall::GrandTransfer grandTransfer;
 bool showRetryTrail=false;
 bool detailedHud=false;
 std::filesystem::path coursePath=L"crown-authored.course";
 unsigned editField=0, courseSlot=0;
 std::wstring editStatus=L"";
 std::vector<screefall::CourseDraft> undoDrafts,redoDrafts;
 static constexpr unsigned historyLimit=24;
 static constexpr std::array<unsigned,11> groupStarts{0,3,6,9,11,14,17,21,24,27,30};
 static constexpr std::array<const wchar_t*,11> groupNames{L"Terrain A",L"Gate / start",L"Rock A",L"Stock",L"Terrain B",L"Rock B",L"Stock pads",L"Alternate line",L"Split sill",L"Finish",L"Runnel"};
 unsigned editGroup() const {return unsigned(std::upper_bound(groupStarts.begin(),groupStarts.end(),editField)-groupStarts.begin()-1);}
 void selectGroup(int delta){auto g=int(editGroup());g=(g+delta+int(groupStarts.size()))%int(groupStarts.size());editField=groupStarts[g];}
 void clearHistory(){undoDrafts.clear();redoDrafts.clear();}
 static bool sameDraft(const screefall::CourseDraft& a,const screefall::CourseDraft& b){
  std::ostringstream x,y;return screefall::writeCourse(x,a)&&screefall::writeCourse(y,b)&&x.str()==y.str();
 }
 static void retain(std::vector<screefall::CourseDraft>& list,const screefall::CourseDraft& d){
  if(list.size()==historyLimit)list.erase(list.begin());list.push_back(d);
 }
 bool author(screefall::CourseDraft d){
  if(ride->frame().result!=Result::Ready){editStatus=L"Reset before editing";return false;}
  if(!d.enabled||!d.valid()){editStatus=L"Edit outside safe bounds";return false;}
  if(ride->course()!=Course::CrownBasin){auto profile=ride->profile();ride.reset();ride=std::make_unique<screefall::Ride>(true,true,Course::CrownBasin,profile,false,screefall::CrownStock{},d);}
  else if(!ride->setDraft(d)){editStatus=L"Edit rejected";return false;}
  clear();fresh();paused=true;camera=Camera::Plan;editStatus=L"Draft rebuilt; Space to ride";return true;
 }
 bool revise(screefall::CourseDraft d){
  if(ride->frame().result!=Result::Ready){editStatus=L"Reset before editing";return false;}
  const auto previous=ride->draft();
  if(!previous.enabled||!d.enabled||!d.valid()){editStatus=L"Edit outside safe bounds";return false;}
  if(sameDraft(previous,d)){editStatus=L"No change";return false;}
  if(!author(d))return false;
  retain(undoDrafts,previous);redoDrafts.clear();return true;
 }
 void history(bool forward){
  if(ride->frame().result!=Result::Ready||!ride->draft().enabled)return;
  auto& from=forward?redoDrafts:undoDrafts;auto& to=forward?undoDrafts:redoDrafts;
  if(from.empty()){editStatus=forward?L"Nothing to redo":L"Nothing to undo";return;}
  const auto previous=ride->draft(),target=from.back();
  if(author(target)){from.pop_back();retain(to,previous);editStatus=forward?L"Edit restored":L"Edit undone";}
 }
 void edit(int direction){
  auto d=ride->draft();if(!d.enabled)return;
  if(!screefall::editCourseField(d,editField,direction)){editStatus=L"Edit outside safe bounds";return;}
  revise(d);
 }

 using Challenge=screefall::PassportRecord;
 using Ledger=screefall::Passport;
 static_assert(unsigned(Course::CrownBasin)==6&&unsigned(Course::WhiteoutGrand)==screefall::passportCourses-1&&unsigned(Profile::DeepSled)==screefall::passportProfiles-1,"Bump passport schema when stock identity changes");
 std::filesystem::path ledgerPath;
 std::wstring ledgerStatus=L"Session-only records";
 bool ledgerBlocked=false,ledgerOpen=false;
 static bool readLedger(std::istream& in,Ledger& dst){return screefall::readPassport(in,dst);}
 bool loadLedger(const std::filesystem::path& path){
  ledgerPath=path;ledgerBlocked=false;
  std::error_code ec;const bool exists=std::filesystem::exists(path,ec);
  if(!ec&&!exists){ledgerStatus=L"New local record ledger";return true;}
  const auto bytes=std::filesystem::file_size(path,ec);
  if(!ec&&bytes<=16384){std::ifstream in(path);if(in&&readLedger(in,challenge)){ledgerStatus=L"Local records loaded";return true;}}
  ledgerBlocked=true;ledgerStatus=L"Record file unreadable/unknown; preserved, session only";return false;
 }
 bool saveLedger(){
  if(ledgerPath.empty()||ledgerBlocked)return false;
  auto tmp=ledgerPath;tmp+=L".tmp-"+std::to_wstring(GetCurrentProcessId());
  {
   std::ofstream out(tmp,std::ios::trunc);
   if(out){
    const bool written=screefall::writePassport(out,challenge);
    out.close();
    if(written&&out&&MoveFileExW(tmp.c_str(),ledgerPath.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
     ledgerStatus=L"Local records saved";return true;
    }
   }
  }
  std::error_code ec;std::filesystem::remove(tmp,ec);ledgerStatus=L"Record save failed; session kept";return false;
 }
 Ledger challenge{};
 unsigned powderTicks=0,surfTicks=0,streak=0,longest=0,earned=0;
 // A recovery receipt is separate from points. Only sustained actual riding
 // observations count; air, pauses, or idle nearby powder cannot create one.
 unsigned dryRun=0,wetRun=0,rejoins=0;
 bool hasSurf=false,flowLost=false;
 void updateRecovery(){
   const auto& f=ride->frame();
   if(f.airborne){dryRun=wetRun=0;return;}
   if(surfing()&&f.supportSamples>=6){dryRun=0;wetRun=std::min(wetRun+1,12u);if(wetRun==12){if(flowLost){++rejoins;flowLost=false;}hasSurf=true;}}
   else{wetRun=0;const float speed=ride->profile()==Profile::Reference?f.speed:f.planarSpeed;
     if((!contact()||f.supportSamples<6)&&speed>.35f){dryRun=std::min(dryRun+1,12u);if(dryRun==12&&hasSurf)flowLost=true;}else dryRun=0;}
 }
 struct FlowHint {unsigned count=0;float dx=0,dz=0;};
 FlowHint nearbyFlow() const {
   FlowHint h;const auto& b=ride->frame().board;
   for(const auto& p:ride->particles()){
     if(!screefall::powderMaterial(p.material)||p.velocity.x<=.5f)continue;
     const float dx=p.position.x-b.x,dz=p.position.z-b.z;
     if(std::abs(dx)>1.8f||std::abs(dz)>1.2f||(std::abs(dx)<.16f&&std::abs(dz)<.12f))continue;
     // Restrict to coherent moving grains near their own local bed, not flying debris.
     const float height=p.position.y-ride->ground(p.position.x,p.position.z);if(height<-.035f||height>.52f)continue;
     ++h.count;h.dx+=dx;h.dz+=dz;
   }
   if(h.count){h.dx/=h.count;h.dz/=h.count;}return h;
 }
 static const wchar_t* causeName(screefall::LossCause c){using C=screefall::LossCause;switch(c){
   case C::SideBoundary:return L"LEFT THE RIDEABLE BANK";case C::RockImpact:return L"ROCK IMPACT";case C::HardLanding:return L"HARD LANDING";case C::UphillBoundary:return L"UPHILL BOUNDARY";case C::FinishAperture:return L"MISSED FINISH APERTURE";default:return L"";}}
 std::wstring recoveryMessage() const{
   const auto& f=ride->frame();if(f.result==Result::Wipeout||f.result==Result::MissedFinish)return std::wstring(causeName(f.lossCause))+L" | R retry";
   if(f.result==Result::Finished)return L"Recovered flow entries: "+std::to_wstring(rejoins);
   if(f.result!=Result::Riding)return L"Read the moving powder; S slows relative to the bed";
   if(f.airborne)return L"AIRBORNE | align heading before touchdown";
   if(surfing()&&f.supportSamples>=6)return flowLost?L"REJOINING FLOW | hold moving support":rejoins?L"FLOW REJOINED | keep a controlled edge":L"FLOW CONNECTED | ride the moving bed";
   if(contact()&&f.supportSamples>=6)return L"MOVING POWDER CONTACT | moving board needed to surf";
   const auto h=nearbyFlow();std::wstring m=flowLost?L"FLOW LOST | ":L"FIRM / NO MOVING SUPPORT | ";
   if(h.count<8)return m+L"no nearby front sampled";
   if(h.dx<-.25f)m+=L"front uphill; consider braking";
   else if(h.dx>.25f)m+=L"front downhill";else m+=L"front alongside";
   if(h.dz>.22f)m+=L" / right";else if(h.dz<-.22f)m+=L" / left";
   return m;
 }
 bool canonical()const{const auto stock=ride->crownStock();return screefall::canonicalPassport(unsigned(ride->course()),ride->draft().enabled,ride->shoulderStart(),stock.west,stock.east);}
 Challenge& record(){return challenge.at(unsigned(ride->course())).at(unsigned(ride->profile()));}
 const Challenge& record()const{return challenge.at(unsigned(ride->course())).at(unsigned(ride->profile()));}
 static unsigned medalFor(unsigned surf,unsigned chain){return screefall::passportMedal(surf,chain);}
 static const wchar_t* medalName(unsigned m){return m==3?L"GOLD":m==2?L"SILVER":m==1?L"BRONZE":L"UNRANKED";}
 void finishRun(){
  earned=medalFor(surfTicks,longest);if(!canonical())return;
  if(!screefall::recordPassportFinish(record(),ride->frame().ticks,surfTicks,longest))return;
  if(!ledgerPath.empty()&&!ledgerBlocked)saveLedger();
 }
 void fresh(bool sameRide=false){grandTransfer.clear();if(!sameRide)retryTrail.clear();powderTicks=surfTicks=streak=longest=earned=0;dryRun=wetRun=rejoins=0;hasSurf=flowLost=false;}
 bool contact() const {const auto& f=ride->frame();return !f.airborne&&f.localSnow>8&&f.flow>.5f&&(ride->profile()==Profile::Reference||f.supportSamples>=6);}
 bool surfing() const {return contact()&&(ride->profile()==Profile::Reference?ride->frame().speed:ride->frame().planarSpeed)>.35f;}
 double carry=0;
 std::chrono::steady_clock::time_point last=std::chrono::steady_clock::now();
 void clear(){left=right=brake=hop=flat=straighten=brace=false;carry=0;}
 void focusLost(){clear();paused=true;}
 void key(WPARAM k,bool down,bool repeat=false) {
  if(k==VK_LEFT||k=='A')left=down;
  if(k==VK_RIGHT||k=='D')right=down;
  if(k==VK_DOWN||k=='S')brake=down;
  if(k==VK_UP||k=='W')flat=down;
  if(k=='Q')straighten=down;
  if(k=='E')brace=down;
  if(!down||repeat)return;
  if(k=='G'){showRetryTrail=!showRetryTrail;return;}
  if(k=='H'){detailedHud=!detailedHud;return;}
  if(k=='B'&&ride->frame().result!=Result::Riding){ledgerOpen=!ledgerOpen;clear();return;}
  if(ledgerOpen){ledgerOpen=false;clear();}
  if(k==VK_SPACE){if(ride->frame().result==Result::Ready){paused=false;ride->drop();retryTrail.observe(ride->frame(),false);}else if(!paused)hop=true;}
  if(k==VK_F8){if(ride->frame().result==Result::Ready){auto d=ride->draft();if(!d.enabled){d.enabled=true;if(ride->course()==Course::CrownBasin){d.west=ride->crownStock().west;d.east=ride->crownStock().east;}if(author(d)){clearHistory();editField=0;}}else{clear();paused=true;camera=Camera::Plan;}}}
  if(k==VK_F9)editField=(editField+1)%screefall::crownEditFields;
  if(ride->draft().enabled&&ride->frame().result==Result::Ready){
   if(k==VK_OEM_4)editField=(editField+screefall::crownEditFields-1)%screefall::crownEditFields;
   if(k==VK_PRIOR)selectGroup(-1);
   if(k==VK_NEXT)selectGroup(1);
   if(k==VK_BACK)history(false);
   if(k==VK_RETURN)history(true);
  }
  if(k==VK_OEM_PLUS||k==VK_ADD)edit(1);
  if(k==VK_OEM_MINUS||k==VK_SUBTRACT)edit(-1);
  if(k==VK_F12&&ride->frame().result==Result::Ready){courseSlot=(courseSlot+1)%3;editStatus=L"Selected slot "+std::to_wstring(courseSlot+1);}
  if(k==VK_F10&&ride->draft().enabled&&ride->frame().result==Result::Ready){
    editStatus=screefall::saveCourseFile(screefall::crownSlotPath(coursePath,courseSlot),ride->draft())?L"Saved selected slot":L"Save failed";
  }
  if(k==VK_F11&&ride->frame().result==Result::Ready){std::ifstream in(screefall::crownSlotPath(coursePath,courseSlot));screefall::CourseDraft d;
    if(screefall::readCourse(in,d)){if(author(d)){clearHistory();editField=0;editStatus=L"Slot loaded; new edit history";}}else editStatus=L"Invalid or missing selected slot";
  }
  if(k=='P'){paused=!paused;clear();}
  if(k=='C')camera=Camera((int(camera)+1)%3);
  if(k=='K'){clear();fresh();paused=false;camera=Camera::Overview;ride->selectProfile(ride->profile()==Profile::Skimmer?Profile::FlowCarve:Profile::Skimmer);}
  if(k=='J'){clear();fresh();paused=false;camera=Camera::Overview;const auto p=ride->profile();ride->selectProfile(p==Profile::TwinRunner?Profile::DeepSled:p==Profile::DeepSled?Profile::FlowCarve:Profile::TwinRunner);}
  if(k=='M'){clear();fresh();paused=false;camera=Camera::Overview;ride->selectProfile(ride->profile()==Profile::Reference?Profile::FlowCarve:Profile::Reference);}
  if(k=='L'&&ride->draft().enabled&&ride->frame().result==Result::Ready){
    auto d=ride->draft();if(d.toggleLaunch())revise(d);else editStatus=L"Enable alternate launch in field 22";
  }
  if(k=='L'&&!ride->draft().enabled&&(ride->course()==Course::CrownBasin||ride->course()==Course::WhiteoutGrand)&&ride->frame().result==Result::Ready){const auto course=ride->course();const auto profile=ride->profile();const bool other=!ride->shoulderStart();const auto stock=ride->crownStock();clear();fresh();ride.reset();ride=std::make_unique<screefall::Ride>(true,true,course,profile,other,stock);}
  if((k=='U'||k=='I')&&ride->course()==Course::CrownBasin&&ride->frame().result==Result::Ready){auto stock=ride->crownStock();if(k=='U')stock.west=screefall::nextStockDepth(stock.west);else stock.east=screefall::nextStockDepth(stock.east);if(ride->draft().enabled){auto d=ride->draft();d.west=stock.west;d.east=stock.east;revise(d);}else if(ride->setCrownStock(stock)){clear();fresh();}}
  if(k=='R'){clear();retryTrail.retry();fresh(true);paused=false;camera=Camera::Overview;ride->reset();}
  if(k=='1'||k=='2'||k=='3'||k=='4'||k=='5'||k=='6'||k=='7'||k=='8'||k==VK_F7||k==VK_F6||k==VK_F5||k==VK_F4||k==VK_F1||k==VK_F2||k==VK_F3){const auto c=k=='8'?Course::WhiteoutGrand:(k=='7'||k==VK_F7)?Course::CrownBasin:(k=='6'||k==VK_F6)?Course::RiftCrossing:(k=='5'||k==VK_F5)?Course::BlackNeedle:(k=='4'||k==VK_F4)?Course::WhiteoutXL:(k=='3'||k==VK_F3)?Course::Whiteout:(k=='2'||k==VK_F2)?Course::RidgeChute:Course::SlateBowl;clear();fresh();clearHistory();editField=0;paused=false;camera=Camera::Overview;const auto profile=ride->profile();ride.reset();ride=std::make_unique<screefall::Ride>(true,true,c,profile);}
 }
 void step(){if(!paused){const bool riding=ride->frame().result==Result::Riding;
  ride->advance({float(right)-float(left),brake,hop,flat,straighten,brace});hop=false;
  if(riding){
   powderTicks+=contact();const bool surf=surfing();surfTicks+=surf;streak=surf?streak+1:0;longest=std::max(longest,streak);
   if(ride->frame().result==Result::Riding||ride->frame().result==Result::Finished)updateRecovery();
   retryTrail.observe(ride->frame(),surf);
   if(ride->course()==Course::WhiteoutGrand){
       const auto& f=ride->frame();
       if(f.result==Result::Riding||f.result==Result::Finished){
           const float boardSpeed=ride->profile()==Profile::Reference?f.speed:f.planarSpeed;
           grandTransfer.observe({f.ticks,f.board.x,boardSpeed,f.airborne,f.hops,f.landings,
              f.upperMovingSupport,f.lowerMovingSupport,f.gritMovingSupport});
       }
       if(f.result==Result::Finished||f.result==Result::Wipeout||f.result==Result::MissedFinish)
           grandTransfer.terminal(f.ticks,f.result==Result::Finished&&f.lossCause==screefall::LossCause::None);
   }
   if(ride->frame().result==Result::Finished)finishRun();
  }
 }}
 struct RenderSortStats {size_t total=0,sorted=0,drawn=0,covered=0;bool stamped=false;};
 void render(HDC dc,int w,int h,bool legacyParticleSort=false,RenderSortStats* sortStats=nullptr,bool legacyFootprintHash=false,uint32_t* dib=nullptr) {
  if(w<1||h<1)return;
  RECT rect{0,0,w,h};
  auto fill=[&](RECT r,COLORREF color){auto b=CreateSolidBrush(color);FillRect(dc,&r,b);DeleteObject(b);};
  for(int y=0;y<h;y+=12){int k=24*y/std::max(h,1);fill({0,y,w,std::min(y+12,h)},RGB(11+k/2,24+k,39+k));}
  auto f=ride->frame();
  const bool skim=ride->profile()==Profile::Skimmer,twin=ride->profile()==Profile::TwinRunner,sled=ride->profile()==Profile::DeepSled,carve=ride->profile()!=Profile::Reference;
  const auto course=ride->course();const bool grand=course==Course::WhiteoutGrand,crown=course==Course::CrownBasin,rift=course==Course::RiftCrossing,needle=course==Course::BlackNeedle,ridge=course==Course::RidgeChute,xl=course==Course::WhiteoutXL,whiteout=course==Course::Whiteout||xl; const float leftBound=grand?-5.53f:crown?-5.53f:rift?-5.53f:needle?-5.53f:whiteout?-4.42f:ridge?-3.5f:-2.9f,finish=screefall::courseFinish(course),width=grand?2.07f:crown?2.07f:rift?2.07f:needle?2.07f:whiteout?2.f:ridge?1.72f:1.35f;
  auto t=[&](float x,float z){return ride->ground(x,z);};
  const bool plan=camera==Camera::Plan,follow=camera==Camera::Rider;
  float scale=std::max(10.f,std::min(w/(follow?4.f:(grand?31.5f:crown?24.5f:rift?21.f:needle?24.0f:whiteout?17.8f:ridge?12.6f:9.3f)),(h-218)/(plan?(grand?5.4f:crown?5.4f:rift?5.4f:needle?5.4f:whiteout?5.2f:ridge?4.4f:3.8f):(follow?2.9f:(grand?14.5f:crown?11.0f:rift?10.4f:needle?10.4f:whiteout?7.5f:ridge?5.2f:4.2f)))));
  const float cx=follow?f.board.x:(grand?8.5f:crown?4.75f:rift?3.35f:needle?4.65f:whiteout?2.7f:ridge?1.4f:0.f),cy=follow?f.board.y:(grand?6.2f:crown?4.8f:rift?5.0f:needle?5.0f:whiteout?4.f:ridge?2.5f:1.65f),cz=follow?f.board.z:0.f;
  auto project=[&](Vec3 p)->POINT{
   return {LONG(w*.50f+scale*(p.x-cx+(plan?0.f:.38f*(p.z-cz)))),
           LONG(h*.51f+scale*(plan?(p.z-cz):(-.72f*(p.y-cy)+.78f*(p.z-cz))))};};
  auto line=[&](POINT a,POINT b,COLORREF color,int width){auto pen=CreatePen(PS_SOLID,width,color);auto prev=SelectObject(dc,pen);MoveToEx(dc,a.x,a.y,nullptr);LineTo(dc,b.x,b.y);SelectObject(dc,prev);DeleteObject(pen);};
  auto poly=[&](std::vector<POINT> pts,COLORREF color){auto b=CreateSolidBrush(color);auto ob=SelectObject(dc,b);auto op=SelectObject(dc,GetStockObject(NULL_PEN));Polygon(dc,pts.data(),int(pts.size()));SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(b);};
  // Scenic silhouette behind live terrain; no extra colliders.
  if(!plan){
   poly({{0,h/2},{0,h*29/100},{w*12/100,h*17/100},{w*22/100,h*37/100},{w*36/100,h*20/100},{w*47/100,h*39/100},{w*61/100,h*15/100},{w*74/100,h*37/100},{w*87/100,h*27/100},{w,h*36/100},{w,h/2}},RGB(21,43,57));
   poly({{0,h*66/100},{0,h*43/100},{w*10/100,h*36/100},{w*25/100,h*47/100},{w*39/100,h*31/100},{w*52/100,h*48/100},{w*70/100,h*34/100},{w*89/100,h*47/100},{w,h*41/100},{w,h*66/100}},RGB(26,50,65));
   // Cutaway follows the actual terrain edge; not a simulated boundary.
   std::vector<POINT> edge;for(int i=0;i<=80;++i){float x=leftBound+(finish+.35f-leftBound)*i/80;edge.push_back(project({x,t(x,width)-.055f,width}));}
   auto base=edge;for(int i=80;i>=0;--i){auto p=edge[i];p.y+=int(scale*.33f);base.push_back(p);}poly(base,RGB(44,59,68));
   for(int i=1;i<=80;++i){auto a=edge[i-1],b=edge[i];a.y+=int(scale*.22f);b.y+=int(scale*.22f);line(a,b,RGB(62,77,80),1);}
  }
  // Actual fixed grain-bed silhouette, guide lines and start/finish embedded in the slope.
  for(int j=0;j<5;j++) {
   float z=-width+j*width*.5f;
   for(int i=0;i<int((finish-leftBound+.35f)*10);i++){float x=leftBound+i*.1f;
    line(project({x,t(x,z)-.06f,z}),project({x+.1f,t(x+.1f,z)-.06f,z}),RGB(36,67,84),2);}
  }
  // Keep the global powder frontier unchanged, but only depth-sort grains whose
  // original GDI bounds overlap the client. A stable sort of this subsequence
  // preserves the old draw order (including equal depth ties).
  struct ProjectedGrain {const ParticleSample* grain;POINT q;int radius;float depth;};
  std::vector<const ParticleSample*> order;
  std::vector<ProjectedGrain> visible;
  std::vector<float> powderX;
  const auto& grains=ride->particles();
  if(legacyParticleSort)order.reserve(grains.size());else visible.reserve(grains.size());
  auto depth=[&](const ParticleSample& p){return plan?p.position.y:p.position.z+.15f*p.position.y-.2f*p.position.x;};
  auto radius=[&](const ParticleSample& p){return std::max(grand?2:1,int(scale*p.radius+.5f));};
  auto inView=[&](const ParticleSample& p,POINT q,int r){return p.material<ride->scene().matCount&&!(q.x<-r||q.x>w+r||q.y<-r||q.y>h+r);};
  for(const auto& p:grains){
   if(screefall::powderMaterial(p.material)&&(!(grand||whiteout||needle||rift||crown)||p.velocity.x>.5f))powderX.push_back(p.position.x);
   if(legacyParticleSort)order.push_back(&p);
   else {const auto q=project(p.position);const int r=radius(p);if(inView(p,q,r))visible.push_back({&p,q,r,depth(p)});}
  }
  float frontier=leftBound; if(!powderX.empty()){auto front=powderX.begin()+powderX.size()*95/100;std::nth_element(powderX.begin(),front,powderX.end());frontier=*front;}
  if(legacyParticleSort)std::stable_sort(order.begin(),order.end(),[&](auto a,auto b){return depth(*a)<depth(*b);});
  else std::stable_sort(visible.begin(),visible.end(),[](const auto& a,const auto& b){return a.depth<b.depth;});
  if(sortStats)*sortStats={grains.size(),legacyParticleSort?order.size():visible.size(),0,0};
  // The GDI null-pen solid ellipse replaces pixels (no blending). If a later
  // grain has the identical integer ellipse bounds, every pixel of the earlier
  // ellipse is overwritten, regardless of intervening draws or grain color.
  // Delete only this exact repeated footprint, never approximate nearby grains.
  if(!legacyParticleSort&&!follow){
   size_t covered=0;
   if(legacyFootprintHash){
    std::unordered_set<screefall::EllipseFootprint,screefall::EllipseFootprintHash> retained;
    retained.reserve(visible.size());
    for(auto it=visible.rbegin();it!=visible.rend();++it)
     if(!retained.insert({int32_t(it->q.x),int32_t(it->q.y),it->radius}).second){it->grain=nullptr;++covered;}
   }else covered=screefall::suppressCoveredFootprints(visible,
      [](const ProjectedGrain& p){return screefall::EllipseFootprint{int32_t(p.q.x),int32_t(p.q.y),p.radius};},
      [](ProjectedGrain& p){p.grain=nullptr;});
   if(sortStats)sortStats->covered=covered;
  }
  HBRUSH brushes[kMaxMaterials][5]{};
  COLORREF colors[kMaxMaterials][5]{};
  // Only use the CPU stamp path with our known top-down 32-bit DIB and bounded radii.
  // Rider and legacy comparison modes intentionally stay on the original GDI path.
  std::array<std::vector<screefall::StampSpan>,17> masks;
  bool stamp=dib&&!follow&&!legacyParticleSort&&!legacyFootprintHash;
  if(stamp)for(const auto& p:visible)if(p.grain){
   if(p.radius<1||p.radius>16){stamp=false;break;}
   if(masks[p.radius].empty()&&!ellipseMask(p.radius,masks[p.radius])){stamp=false;break;}
  }
  for(int i=0;i<int(ride->scene().matCount);i++)for(int j=0;j<5;j++){
   const auto c=ride->scene().mat[i].color;
   const float k=.66f+.085f*j;
   colors[i][j]=RGB(int(c[0]*255*k),int(c[1]*255*k),int(c[2]*255*k));
   if(!stamp)brushes[i][j]=CreateSolidBrush(colors[i][j]);
  }
  if(sortStats)sortStats->stamped=stamp;
  HGDIOBJ op=nullptr,ob=nullptr;
  if(stamp)GdiFlush();
  else {op=SelectObject(dc,GetStockObject(NULL_PEN));ob=GetCurrentObject(dc,OBJ_BRUSH);}
  auto draw=[&](const ParticleSample& p,POINT q,int r){
   int shade=std::clamp(int((p.position.y-.5f)*1.7f),0,4);
   if(screefall::powderMaterial(p.material))shade=std::clamp(3+int(p.velocity.x*.7f),0,4);
   if(stamp){
    const auto c=colors[p.material][shade];
    const uint32_t rgb=(uint32_t(GetRValue(c))<<16)|(uint32_t(GetGValue(c))<<8)|GetBValue(c);
    screefall::stampEllipse(dib,w,h,q.x,q.y,rgb,masks[r]);
   }else {SelectObject(dc,brushes[p.material][shade]);Ellipse(dc,q.x-r,q.y-r,q.x+r+1,q.y+r+1);}
   if(sortStats)++sortStats->drawn;};
  if(legacyParticleSort)for(auto* p:order){const auto q=project(p->position);const int r=radius(*p);if(inView(*p,q,r))draw(*p,q,r);}
  else for(const auto& p:visible)if(p.grain)draw(*p.grain,p.q,p.radius);
  if(!stamp){SelectObject(dc,ob);SelectObject(dc,op);for(auto& row:brushes)for(auto b:row)if(b)DeleteObject(b);}
  // Historical line only: thin segments show where actual board observations
  // were made on the same ride configuration, never where future powder will be.
  if(showRetryTrail&&retryTrail.available()){
   const auto& trail=retryTrail.previous();
   auto colour=[](screefall::TrailContact c){return c==screefall::TrailContact::Flow?RGB(89,222,193):c==screefall::TrailContact::Air?RGB(180,158,241):RGB(176,180,188);};
   for(size_t i=1;i<trail.points.size();++i){
    const auto& a=trail.points[i-1];const auto& b=trail.points[i];
    line(project(a.pos),project(b.pos),colour(b.contact),2);
   }
   const auto end=project(trail.points.back().pos);
   if(!trail.truncated){
    const auto c=trail.end==Result::Wipeout||trail.end==Result::MissedFinish?RGB(255,120,80):trail.end==Result::Finished?RGB(255,218,110):RGB(176,180,188);
    line({end.x-5,end.y-5},{end.x+5,end.y+5},c,2);line({end.x-5,end.y+5},{end.x+5,end.y-5},c,2);
   }
  }
  const auto& finishDraft=ride->draft();
  const bool aperture=finishDraft.enabled&&finishDraft.finishEnabled;
  const float span=aperture?finishDraft.finishHalfWidth:width;
  const float center=aperture?finishDraft.finishZ:0.f;
  for(int i=0;i<16;i++) {float z=center-span+i*span/8;
   line(project({finish,t(finish,z)+.14f,z}),project({finish,t(finish,z+span/8)+.14f,z+span/8}),i%2?RGB(255,198,90):RGB(232,240,244),4);}
  // Mark actual trigger and interception apron; ground overlay only.
  if(grand){
   auto stripe=[&](float x,float z0,float z1,COLORREF color){for(int i=0;i<10;i+=2){float a=z0+(z1-z0)*i/10,b=z0+(z1-z0)*(i+1)/10;line(project({x,t(x,a)+.14f,a}),project({x,t(x,b)+.14f,b}),color,3);}};
   stripe(1.8f,-width,width,f.secondRelease?RGB(113,233,218):RGB(255,196,91));
   stripe(5.3f,-1.79f,-.25f,RGB(107,191,255));
   stripe(9.65f,-width,width,f.thirdRelease?RGB(113,233,218):RGB(255,196,91));
   stripe(13.65f,.25f,1.79f,RGB(255,204,128));
  }
  if(rift){
   // Mark both real material lanes rather than drawing the avalanche front.
   for(float x=1.45f;x<4.45f;x+=.55f)line(project({x,t(x,-.65f)+.14f,-.65f}),project({x+.23f,t(x+.23f,-.65f)+.14f,-.65f}),RGB(242,220,146),2);
   for(float x=4.9f;x<9.f;x+=.55f)line(project({x,t(x,.9f)+.14f,.9f}),project({x+.23f,t(x+.23f,.9f)+.14f,.9f}),RGB(113,233,218),2);
  }
  if(needle){
   auto stripe=[&](float x,float z0,float z1,COLORREF color){for(int i=0;i<10;i+=2){float a=z0+(z1-z0)*i/10,b=z0+(z1-z0)*(i+1)/10;line(project({x,t(x,a)+.14f,a}),project({x,t(x,b)+.14f,b}),color,3);}};
   if(!f.secondRelease){stripe(1.7f,-width,width,RGB(255,196,91));stripe(4.55f,-1.39f,-.28f,RGB(255,196,91));}
   for(float x=4.75f;x<8.0f;x+=.55f){
    const float z=-.83f;line(project({x,t(x,z)+.15f,z}),project({x+.22f,t(x+.22f,z)+.15f,z}),RGB(113,233,218),2);
   }
  }
  if(whiteout){
   auto mark=[&](float x,float z0,float z1,COLORREF col){for(int i=0;i<10;i+=2){float a=z0+(z1-z0)*i/10,b=z0+(z1-z0)*(i+1)/10;line(project({x,t(x,a)+.14f,a}),project({x,t(x,b)+.14f,b}),col,3);}};
   if(!f.secondRelease)mark(.35f,-width,width,RGB(255,196,91));
   if(xl&&!f.thirdRelease){mark(4.05f,-width,width,RGB(228,150,82));mark(7.30f,.45f,1.57f,RGB(228,150,82));}
   for(float x=3.9f;x<7.45f;x+=.55f){
    float z=-.64f;auto a=project({x,t(x,z)+.15f,z}),b=project({x+.19f,t(x+.19f,z)+.15f,z});
    line(a,b,RGB(113,233,218),2);
    line(b,project({x+.07f,t(x+.07f,z-.10f)+.15f,z-.10f}),RGB(113,233,218),2);
   }
  }
  if(ride->draft().enabled&&f.result==Result::Ready){const auto d=ride->draft();
   for(float z=-width;z<width;z+=.22f)line(project({d.gateX,t(d.gateX,z)+.16f,z}),project({d.gateX,t(d.gateX,z+.11f)+.16f,z+.11f}),d.splitGate&&z>=0?RGB(107,191,255):RGB(255,196,91),3);
   if(d.splitGate)for(float z=-1.7f;z<-.08f;z+=.20f)
       line(project({d.triggerX,t(d.triggerX,z)+.16f,z}),project({d.triggerX,t(d.triggerX,z+.10f)+.16f,z+.10f}),RGB(220,245,255),2);
   auto cross=[&](float x,float z,COLORREF color){auto q=project({x,t(x,z)+.16f,z});line({q.x-7,q.y},{q.x+7,q.y},color,2);line({q.x,q.y-7},{q.x,q.y+7},color,2);};
   cross(d.hillX,d.hillZ,RGB(113,233,218));cross(d.hazardX,d.hazardZ,RGB(255,111,80));
   // Show actual selected stock footprints and the alternative launch, not a forced route.
   auto pad=[&](screefall::CrownReservoir q,int side,COLORREF color){
    if((side<0?d.west:d.east)==0)return;
    float x0=-5.38f+(float(q.first)-.5f)*screefall::crownStockPitch;
    float x1=x0+q.columns*screefall::crownStockPitch;
    float z0=side*3.5f*screefall::crownStockPitch,z1=side*22.5f*screefall::crownStockPitch;
    auto point=[&](float x,float z){return project({x,t(x,z)+.20f,z});};
    line(point(x0,z0),point(x1,z0),color,2);line(point(x1,z0),point(x1,z1),color,2);
    line(point(x1,z1),point(x0,z1),color,2);line(point(x0,z1),point(x0,z0),color,2);
   };
   pad(d.westPad,-1,RGB(226,246,255));pad(d.eastPad,1,RGB(92,170,255));
   cross(d.startX,d.startZ,RGB(255,196,91));
   if(d.alternateEnabled)cross(d.alternateX,d.alternateZ,RGB(178,143,250));
   cross(d.hill2X,d.hill2Z,RGB(88,180,224));cross(d.hazard2X,d.hazard2Z,RGB(235,146,68));
   if(d.runnelDepth>0.f)for(int i=0;i<24;++i){
    float x0=d.runnelX-d.runnelHalfLength+2*d.runnelHalfLength*i/24.f;
    float x1=d.runnelX-d.runnelHalfLength+2*d.runnelHalfLength*(i+1)/24.f;
    for(float side:{-1.f,0.f,1.f}){
     float z0=d.runnelCentre(x0)+side*d.runnelHalfWidth,z1=d.runnelCentre(x1)+side*d.runnelHalfWidth;
     if(side!=0.f||i%2==0)line(project({x0,t(x0,z0)+.17f,z0}),project({x1,t(x1,z1)+.17f,z1}),RGB(142,232,202),2);
    }
   }
  }
  auto rider=project(f.board);
  // Heading marker follows actual commanded physical board pose, independent of camera.
  if(carve){
    const float hx=std::cos(f.heading),hz=std::sin(f.heading);
    line(rider,project({f.board.x+.44f*hx,f.board.y+.08f,f.board.z+.44f*hz}),RGB(255,196,91),3);
  }
  auto ground=project({f.board.x,t(f.board.x,f.board.z),f.board.z});
  if(f.airborne)line(rider,ground,RGB(250,218,143),1);
  // Readable stance over the actual contact board, not a new collision body.
  auto boot=project({f.board.x+.02f,f.board.y+.12f,f.board.z});
  if(!plan){auto hip=project({f.board.x+(brake?-.10f:.06f),f.board.y+.32f,f.board.z+f.lateral*.065f});
   auto head=project({f.board.x+(brake?-.13f:.12f),f.board.y+.53f,f.board.z+f.lateral*.085f});
   auto shoulder=project({f.board.x+.045f,f.board.y+.43f,f.board.z+f.lateral*.065f});
   line(boot,hip,RGB(22,38,46),5);line(hip,head,RGB(234,162,76),7);
   line(shoulder,project({f.board.x+.18f,f.board.y+.34f,f.board.z-.13f}),RGB(240,187,107),3);
   line(shoulder,project({f.board.x-.15f,f.board.y+.34f,f.board.z+.13f}),RGB(240,187,107),3);
   poly({{head.x-4,head.y-4},{head.x+4,head.y-4},{head.x+5,head.y+2},{head.x-3,head.y+3}},RGB(241,241,224));}
  const int marker=follow?40:25;line(rider,{rider.x,rider.y-marker},RGB(255,191,76),1);
  POINT triangle[3]={{rider.x-6,rider.y-marker-5},{rider.x+6,rider.y-marker-5},{rider.x,rider.y-marker+4}};
  auto b=CreateSolidBrush(RGB(255,191,76));auto prev=SelectObject(dc,b);auto pen=SelectObject(dc,GetStockObject(NULL_PEN));Polygon(dc,triangle,3);SelectObject(dc,pen);SelectObject(dc,prev);DeleteObject(b);
  // Compact header, telemetry, objective and relative avalanche frontier. Units reflect real sampled state.
  const bool compact=screefall::compactRideMode(detailedHud,ride->draft().enabled,ledgerOpen);
  if(!compact){fill({0,0,w,94},RGB(12,24,34));fill({0,h-180,w,h},RGB(14,28,40));}
  SetBkMode(dc,TRANSPARENT);
  auto font=CreateFontW(26,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
  auto small=CreateFontW(17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
  auto oldFont=SelectObject(dc,font);
  auto label=[&](int x,int y,const std::wstring& s,COLORREF color){SetTextColor(dc,color);TextOutW(dc,x,y,s.c_str(),int(s.size()));};
  const wchar_t* state=paused?L"PAUSED":f.result==Result::Ready?L"READY / DROP IN":f.result==Result::Finished?L"FINISH / R TO RIDE AGAIN":f.result==Result::MissedFinish?L"MISSED FINISH / R TO RETRY":f.result==Result::Wipeout?L"WIPEOUT / R TO RETRY":f.airborne?L"AIRBORNE":L"RIDING";
  wchar_t stats[256];
  if(compact){
   const wchar_t* courseName=grand?L"WHITEOUT GRAND":crown?L"CROWN BASIN":rift?L"RIFT CROSSING":needle?L"BLACK NEEDLE":xl?L"WHITEOUT XL":whiteout?L"WHITEOUT CASCADE":ridge?L"RIDGE CHUTE":L"SLATE BOWL";
   const wchar_t* rig=twin?L"Twin Runner":sled?L"Deep Sled":skim?L"Skimmer":carve?L"Flow Carve":L"Reference";
   screefall::RideHudLines lines;
   lines.course=std::wstring(courseName)+L" / "+rig;lines.state=state;
   lines.stateColor=f.result==Result::Wipeout||f.result==Result::MissedFinish?RGB(255,111,80):RGB(255,195,110);
   lines.controls=carve?L"A/D carve | S brake | Space drop/hop | W flat | Q straighten | E brace":L"A/D lean | S brake | Space drop/hop";
   lines.navigation=L"1-8 courses | M/K/J rig | C camera | P pause | H details | B records";
   lines.primary=paused?L"Paused | P resume":f.result==Result::Ready?L"Ride the moving snow, then finish intact | Space to drop":
      f.result==Result::Finished?std::wstring(medalName(earned))+L" FINISH | R ride again":recoveryMessage();
   lines.primaryColor=flowLost||f.lossCause!=screefall::LossCause::None?RGB(255,170,92):RGB(113,233,218);
   if(f.result==Result::Ready){
     lines.secondary=std::wstring(canonical()?L"Ranked ride":L"Free ride")+L" | Gold: 1.5s surf, 0.75s uninterrupted"+((crown||grand)?L" | L launch":L"");
   }else if(f.result==Result::Finished){
     swprintf_s(stats,L"%.2fs | Surf %.2fs / best chain %.2fs | %ls",f.ticks/60.f,surfTicks/60.f,longest/60.f,canonical()?L"ranked":L"free ride");lines.secondary=stats;
   }else{
     swprintf_s(stats,L"%.1f m/s | surf %.2fs | chain %.2fs",carve?f.planarSpeed:f.speed,surfTicks/60.f,streak/60.f);lines.secondary=stats;
   }
   if(grand){
     using Stage=screefall::GrandTransferStage;const auto stage=grandTransfer.stage();
     const wchar_t* next=stage==Stage::White?L"ride white powder":stage==Stage::Hop?L"hop the middle crest":stage==Stage::Blue?L"land and reconnect to blue":stage==Stage::Gold?L"ride golden powder":stage==Stage::Finish?L"finish intact":stage==Stage::Complete?L"COMPLETE":L"retry";
     lines.trail=std::wstring(L"Optional Triple Transfer: ")+next;
   }else if(showRetryTrail||retryTrail.available())lines.trail=showRetryTrail?L"G hide previous line | grey firm / teal flow / violet air":L"G show previous line | actual last ride";
   else lines.trail=L"R retry | F8 edit / F11 load while ready";
   if(retryTrail.available()&&grand)lines.trail+=showRetryTrail?L" | G hide line":L" | G last line";
   screefall::drawCompactRideHud(dc,w,h,font,small,lines);
   SelectObject(dc,small);
  }else{
  label(20,10,grand?L"SCREEFALL  /  WHITEOUT GRAND":crown?L"SCREEFALL  /  CROWN BASIN":rift?L"SCREEFALL  /  RIFT CROSSING":needle?L"SCREEFALL  /  BLACK NEEDLE":xl?L"SCREEFALL  /  WHITEOUT XL":whiteout?L"SCREEFALL  /  WHITEOUT CASCADE":ridge?L"SCREEFALL  /  RIDGE CHUTE":L"SCREEFALL  /  SLATE BOWL",RGB(232,244,252));
  label(std::max(420,w-385),10,state,f.result==Result::Wipeout?RGB(255,111,80):RGB(255,195,110));
  SelectObject(dc,small);
  label(20,46,twin?L"TWIN RUNNER | A/D rail carve, W slip, Q straighten, S brake, E brace, Space drop/hop":sled?L"DEEP SLED | A/D wide carve, W slip, Q straighten, S brake, E brace, Space drop/hop":skim?L"SKIMMER | A/D turn, W slip, Q straighten, S brake, E brace, Space bigger hop":carve?L"FLOW CARVE  |  A/D turn, W flat edge, Q straighten, S brake, E brace, Space drop/hop":L"REFERENCE  |  A/D lean, S brake, Space drop/hop",RGB(167,208,226));
  label(std::max(20,w-265),69,L"M/K/J rig  |  B records  |  H compact",RGB(255,198,91));
  label(20,69,L"1 Slate / 2 Ridge / 3 Whiteout / 4 XL / 5 Needle / 6 Rift / 7 Crown / 8 Grand   F8 edit / F11 load",RGB(118,163,188));
  swprintf_s(stats,L"%.2f m/s   |   Edge %d%%   |   Powder bed +%.0f cm   |   Local flow %.2f m/s   |   %u landed",
       carve?f.planarSpeed:f.speed,int(f.edge*100),f.support*100,f.flow,f.landings);
  label(20,h-147,stats,RGB(221,237,242));
  if(canonical()){const auto& r=record();swprintf_s(stats,L"CHALLENGE %ls | %u finishes | PB %.2fs / surf %.2fs / chain %.2fs",medalName(r.medal),r.finishes,r.fastest/60.f,r.bestSurf/60.f,r.bestStreak/60.f);}
  else swprintf_s(stats,grand?(ride->shoulderStart()?L"FREE RIDE | right ice apron | L toggles launch while READY":L"FREE RIDE | central powder | L toggles launch while READY"):L"FREE RIDE | modified course/stock/launch | no official record");
  label(20,h-171,stats,RGB(255,198,91));
  if(ride->draft().enabled){
    const auto d=ride->draft();const wchar_t* names[]={L"Hill X",L"Hill Z",L"Hill rise",L"Gate X",L"Start X",L"Start Z",L"Rock X",L"Rock Z",L"Rock rows",L"West rows",L"East rows",L"Hill 2 X",L"Hill 2 Z",L"Hill 2 rise",L"Rock 2 X",L"Rock 2 Z",L"Rock 2 rows",L"West pad length",L"West pad offset",L"East pad length",L"East pad offset",L"Enable alternate",L"Alt start X",L"Alt start Z",L"Split sill",L"West sensor X",L"West grain count",L"Finish aperture",L"Finish centre Z",L"Finish half-width",L"Runnel X",L"Runnel Z",L"Runnel sweep",L"Runnel half-length",L"Runnel half-width",L"Runnel depth"};
    const float values[]={d.hillX,d.hillZ,d.hillHeight,d.gateX,d.startX,d.startZ,d.hazardX,d.hazardZ,float(d.hazardRows),float(d.west),float(d.east),d.hill2X,d.hill2Z,d.hill2Height,d.hazard2X,d.hazard2Z,float(d.hazard2Rows),float(d.westPad.columns),float(d.westPad.first),float(d.eastPad.columns),float(d.eastPad.first),float(d.alternateEnabled),d.alternateX,d.alternateZ,float(d.splitGate),d.triggerX,float(d.triggerCount),float(d.finishEnabled),d.finishZ,d.finishHalfWidth,d.runnelX,d.runnelZ,d.runnelSweep,d.runnelHalfLength,d.runnelHalfWidth,d.runnelDepth};
    static_assert(sizeof(names)/sizeof(names[0])==screefall::crownEditFields);
    static_assert(sizeof(values)/sizeof(values[0])==screefall::crownEditFields);
    fill({14,158,w-14,226},RGB(13,27,40));
    const bool ready=f.result==Result::Ready;
    swprintf_s(stats,L"EDIT %u/%u  %ls | %ls = %.2f%ls",editField+1,screefall::crownEditFields,groupNames[editGroup()],names[editField],values[editField],ready?L" | +/-":L" | locked");label(20,160,stats,RGB(255,198,91));
    if(d.splitGate){fill({14,135,w-14,158},RGB(13,27,40));swprintf_s(stats,L"EAST SILL %ls | moving west grains %u/%u",f.secondRelease?L"RELEASED":L"HELD",f.triggerStock,d.triggerCount);label(20,138,stats,RGB(255,198,91));}
    const std::wstring status=ready?editStatus+(d.alternateEnabled?L" | L switches":L""):
      (d.alternateEnabled?L"Draft locked | R reset, then L alternate":L"Draft locked | R reset");
    label(20,181,L"Slot "+std::to_wstring(courseSlot+1)+L" (F12) | "+(d.alternateSelected?L"ALT launch | ":L"PRIMARY launch | ")+status,RGB(167,208,226));
    if(ready)label(20,202,L"PgUp/PgDn group | [ / F9 field | Backspace undo ("+std::to_wstring(undoDrafts.size())+L") | Enter redo ("+std::to_wstring(redoDrafts.size())+L") | F10/F11 save/load",RGB(167,208,226));
  }else if(!editStatus.empty()&&!crown){label(20,99,editStatus,RGB(255,198,91));}
  else if(crown){fill({14,135,600,158},RGB(13,27,40));const auto stock=ride->crownStock();swprintf_s(stats,L"STOCK LAB | U west %u rows / I east %u rows (READY) | L launch",stock.west,stock.east);label(20,138,stats,RGB(167,208,226));}
  if(grand){
    fill({14,96,805,119},RGB(13,27,40));
    swprintf_s(stats,L"GRAND | middle %ls / lower %ls | upstream moving grains %u/40 | support W/B/G %u/%u/%u",f.secondRelease?L"OPEN":L"HELD",f.thirdRelease?L"OPEN":L"HELD",f.triggerStock,f.upperMovingSupport,f.lowerMovingSupport,f.gritMovingSupport);
    label(20,99,stats,RGB(255,198,91));
    using Stage=screefall::GrandTransferStage;
    const auto stage=grandTransfer.stage();
    const wchar_t* next=stage==Stage::White?L"Ride white powder":
        stage==Stage::Hop?L"Hop across the middle crest":
        stage==Stage::Blue?L"Land, reconnect to blue powder":
        stage==Stage::Gold?L"Ride lower golden powder":
        stage==Stage::Finish?L"Finish intact":
        stage==Stage::Complete?L"COMPLETE":L"Not completed / R retry";
    fill({14,140,std::min(w-14,810),163},RGB(13,27,40));
    swprintf_s(stats,L"TRIPLE TRANSFER (optional) | %ls | white %ls / air %ls / blue %ls / gold %ls",
        next,grandTransfer.whiteTick()?L"+":L"-",grandTransfer.hopTick()?L"+":L"-",
        grandTransfer.blueTick()?L"+":L"-",grandTransfer.goldTick()?L"+":L"-");
    label(20,142,stats,stage==Stage::Complete?RGB(113,233,218):RGB(230,190,114));
  }
  if(carve){
    swprintf_s(stats,L"Heading %+.0f deg   |   Slip %+.2f m/s   |   Powder carrier %.2f / %.2f m/s",f.heading*57.29578f,f.slip,f.carrierX,f.carrierZ);
    label(20,h-126,stats,RGB(184,221,230));
    if(crown){fill({14,96,730,119},RGB(13,27,40));swprintf_s(stats,L"CONFLUENCE | moving support white %u / blue %u / grit %u",f.upperMovingSupport,f.lowerMovingSupport,f.gritMovingSupport);label(20,99,stats,RGB(255,198,91));}
    if(rift){fill({14,96,710,119},RGB(13,27,40));swprintf_s(stats,L"%ls | white %u/40 | moving support white %u / blue %u",f.secondRelease?L"BLUE GATE OPEN":L"BLUE GATE HELD",f.triggerStock,f.upperMovingSupport,f.lowerMovingSupport);label(20,99,stats,RGB(255,198,91));}
    if(needle){swprintf_s(stats,L"%ls | moving upstream grains %u / 40",f.secondRelease?L"THROAT CORNICE OPEN":L"THROAT CORNICE HELD",f.triggerStock);label(20,99,stats,RGB(255,198,91));}
    if(xl){swprintf_s(stats,L"%ls | upstream moving grains %u / 40",f.thirdRelease?L"THIRD CORNICE OPEN":L"THIRD CORNICE HELD",f.triggerStock);label(20,99,stats,RGB(255,198,91));}
    if(twin||sled){const int sy=(grand||xl||needle||rift||crown)?117:99;fill({14,sy-2,540,sy+20},RGB(13,27,40));swprintf_s(stats,L"Native %ls support: left %u / right %u | edge factor %.2f",twin?L"runner":L"sled",f.leftSupport,f.rightSupport,f.supportGrip);label(20,sy,stats,RGB(255,198,91));}
    if(skim){swprintf_s(stats,L"Skimmer: landing %.2f m/s closing / %.2f m/s slip | %u hard landings",f.landingClosing,f.landingSlip,f.hardLandings);label(20,(grand||xl||needle||rift||crown)?117:99,stats,RGB(255,198,91));}
  }else{
    label(20,h-126,grand?(ride->shoulderStart()?L"GRAND / right ice apron launch / L toggles while READY":L"GRAND / central powder launch / L toggles while READY"):crown?L"CROWN / L toggles launch line while READY; steer into converging powder":rift?L"RIFT / ride white; hop crest after blue gate; land on blue":needle?L"NEEDLE / headwall - throat - runout":whiteout?(f.secondRelease?L"CORNICE OPEN / brake and enter teal outlet":L"Amber lip releases second cornice"):ridge?L"RIDGE / powder chute and firm shelf":L"SLATE / carve around outcrop",RGB(167,208,226));
  }
  const wchar_t* mode=f.airborne?L"AIRBORNE":f.braced?(surfing()?L"BRACED IN MOVING POWDER":L"EDGE BRACE / SHEDDING SLIP"):surfing()?L"SURFING MOVING POWDER":contact()?L"POWDER PASSING BOARD":brake?L"BRAKING / WAITING":f.localSnow>8?L"SETTLED POWDER":L"FIRM GROUND";
  if(f.result==Result::Finished)swprintf_s(stats,L"%ls FINISH | Surf %.2fs | chain %.2fs | %ls",medalName(earned),surfTicks/60.f,longest/60.f,canonical()?L"ranked":L"free ride");
  else swprintf_s(stats,L"%ls | Surf %.2fs | chain %.2fs | Silver 0.33s / Gold 1.5s+0.75s chain",mode,surfTicks/60.f,streak/60.f);
  label(20,h-101,stats,surfing()?RGB(113,233,218):RGB(236,180,108));
  swprintf_s(stats,L"Native %u total / %u movable authored / %u powder moving >0.5 m/s",f.sampledTotal,f.authoredFree,f.movingPowder);
  label(20,h-82,stats,RGB(167,208,226));
  label(20,h-62,recoveryMessage(),flowLost||f.lossCause!=screefall::LossCause::None?RGB(255,170,92):RGB(113,233,218));
  if(showRetryTrail){
   const auto& old=retryTrail.previous();
   const std::wstring msg=!retryTrail.available()?L"LINE HISTORY ON | ride, then R to see previous line":
    L"LAST RUN | grey firm / teal flowing / violet air | "+std::wstring(old.truncated?L"partial trace":old.end==Result::Finished?L"finish X":old.end==Result::Wipeout||old.end==Result::MissedFinish?causeName(old.cause):L"retry point X");
   fill({0,h-202,w,h-180},RGB(14,28,40));
   label(20,h-200,msg+L" | G hide",RGB(180,190,208));
  }else if(retryTrail.available()){fill({0,h-202,w,h-180},RGB(14,28,40));label(20,h-200,L"G show previous line | actual last ride, not a forecast",RGB(180,190,208));}
  }
  const int bar0=20,bar1=std::max(21,w-20),y=h-23;
  fill({bar0,y,bar1,y+7},RGB(39,62,77));
  auto pos=[&](float x){return bar0+int((bar1-bar0)*std::clamp((x-leftBound)/(finish-leftBound),0.f,1.f));};
  if(!powderX.empty())fill({bar0,y,pos(frontier),y+7},RGB(128,192,223));
  if(grand){for(float x:{1.8f,5.3f,9.65f,13.65f})fill({pos(x)-1,y-4,pos(x)+2,y+11},RGB(255,198,90));}
  if(rift){fill({pos(1.45f)-1,y-4,pos(1.45f)+2,y+11},f.secondRelease?RGB(98,143,151):RGB(255,198,90));fill({pos(4.55f)-1,y-2,pos(4.55f)+2,y+9},RGB(113,233,218));}
  if(needle){fill({pos(1.7f)-1,y-4,pos(1.7f)+2,y+11},f.secondRelease?RGB(98,143,151):RGB(255,198,90));fill({pos(4.55f)-1,y-2,pos(4.55f)+2,y+9},RGB(113,233,218));}
  if(whiteout){fill({pos(.35f)-1,y-4,pos(.35f)+2,y+11},f.secondRelease?RGB(98,143,151):RGB(255,198,90));
   fill({pos(3.6f)-1,y-2,pos(3.6f)+2,y+9},RGB(113,233,218));}
  fill({pos(f.board.x)-3,y-4,pos(f.board.x)+4,y+11},RGB(255,187,63));
  if(compact)swprintf_s(stats,L"%.1fs | score %u | amber board / blue snow",f.ticks/60.f,unsigned(f.score*100));
  else swprintf_s(stats,(grand||whiteout||needle||rift||crown)?L"Powder downstream of upper gate: %u / %u   |   %0.1f s   |   score %u":L"Beyond gate: %u / %u   |   %0.1f s   |   score %u",f.snowPast,f.snowCount,f.ticks/60.f,unsigned(f.score*100));
  label(20,h-42,stats,RGB(157,199,220));
  if(ledgerOpen){
   fill({10,94,w-10,h-15},RGB(11,25,37));
   SelectObject(dc,font);label(22,108,L"PERSONAL MOUNTAIN PASSPORT",RGB(232,244,252));
   SelectObject(dc,small);label(22,143,ledgerStatus+L" | Highest medal / independent fastest finish",RGB(167,208,226));
   const wchar_t* courseNames[]={L"Slate",L"Ridge",L"Whiteout",L"Whiteout XL",L"Needle",L"Rift",L"Crown",L"Grand"};
   const wchar_t* profiles[]={L"Reference",L"Flow Carve",L"Skimmer",L"Twin",L"Deep Sled"};
   const int left=std::min(155,std::max(78,w/5)),col=std::max(1,(w-left-22)/5),row=std::max(14,std::min(52,(h-280)/int(screefall::passportCourses)));
   for(unsigned p=0;p<5;++p)label(left+int(p)*col+4,175,profiles[p],RGB(118,163,188));
   for(unsigned c=0;c<challenge.size();++c){
    const int y=200+int(c)*row;
    if(c==unsigned(ride->course()))fill({18,y,w-18,y+row-2},RGB(27,50,64));
    label(22,y+3,courseNames[c],RGB(232,244,252));
    for(unsigned p=0;p<5;++p){const auto& r=challenge[c][p];
     const int x=left+int(p)*col+4;
     const auto color=r.medal==3?RGB(255,218,105):r.medal==2?RGB(188,221,233):r.medal==1?RGB(225,161,101):RGB(100,135,153);
     if(r.medal)swprintf_s(stats,L"%ls  %.2fs",medalName(r.medal),r.fastest/60.f);else swprintf_s(stats,L"---");
     label(x,y+3,stats,color);
    }
   }
   const Challenge r=record();
   swprintf_s(stats,L"Selected course/rig: %u finishes | best surf %.2fs | chain %.2fs",r.finishes,r.bestSurf/60.f,r.bestStreak/60.f);
   label(22,std::min(h-65,205+int(challenge.size())*row),stats,RGB(167,208,226));
   label(22,h-39,L"B closes | 1-8 course / M K J rig | standard stock finishes only",RGB(255,198,91));
  }
  SelectObject(dc,oldFont);DeleteObject(font);DeleteObject(small);
 }
 void paint(HWND wnd) {
  RECT rect;GetClientRect(wnd,&rect); PAINTSTRUCT ps;HDC dc=BeginPaint(wnd,&ps);
  int w=rect.right,h=rect.bottom;if(w<1||h<1){EndPaint(wnd,&ps);return;}
  auto buf=CreateCompatibleDC(dc);
  BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
  void* bits=nullptr;auto bmp=buf?CreateDIBSection(buf,&bi,DIB_RGB_COLORS,&bits,nullptr,0):nullptr;
  if(!bmp&&buf)bmp=CreateCompatibleBitmap(dc,w,h);
  if(!buf||!bmp){if(bmp)DeleteObject(bmp);if(buf)DeleteDC(buf);render(dc,w,h);EndPaint(wnd,&ps);return;}
  auto old=SelectObject(buf,bmp);
  render(buf,w,h,false,nullptr,false,static_cast<uint32_t*>(bits));
  BitBlt(dc,0,0,w,h,buf,0,0,SRCCOPY);SelectObject(buf,old);DeleteObject(bmp);DeleteDC(buf);EndPaint(wnd,&ps);
 }
 bool save(const std::filesystem::path& path) {
  const int w=1120,h=760;
  BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
  void* data=nullptr;auto dc=CreateCompatibleDC(nullptr);auto bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&data,nullptr,0);
  if(!dc||!bmp||!data){if(bmp)DeleteObject(bmp);if(dc)DeleteDC(dc);return false;}
  auto old=SelectObject(dc,bmp);render(dc,w,h,false,nullptr,false,static_cast<uint32_t*>(data));GdiFlush();
  BITMAPFILEHEADER fh{};fh.bfType=0x4d42;fh.bfOffBits=sizeof(fh)+sizeof(BITMAPINFOHEADER);fh.bfSize=fh.bfOffBits+w*h*4;
  FILE* out=nullptr;_wfopen_s(&out,path.c_str(),L"wb");bool ok=false;
  if(out){ok=fwrite(&fh,sizeof(fh),1,out)==1 && fwrite(&bi.bmiHeader,sizeof(bi.bmiHeader),1,out)==1 && fwrite(data,w*h*4,1,out)==1;fclose(out);}
  SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);return ok;
 }
};
// Hidden DIB rendering on real native CUDA snapshots, not foreground input or a FPS claim.
int renderCullWitness(std::filesystem::path dir){
 std::filesystem::create_directories(dir);View v;
 unsigned checks=0,fail=0;auto test=[&](bool ok,const char* msg){++checks;if(!ok){++fail;std::fprintf(stderr,"FAIL %s\n",msg);}};
 constexpr int w=1120,h=760;const size_t bytes=size_t(w)*h*4;
 BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
 auto dc=CreateCompatibleDC(nullptr);void* data=nullptr;auto bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&data,nullptr,0);
 if(!dc||!bmp||!data){if(bmp)DeleteObject(bmp);if(dc)DeleteDC(dc);return 2;}
 auto previous=SelectObject(dc,bmp);std::vector<unsigned char> reference(bytes);
 using clock=std::chrono::steady_clock;
 double oldSum=0,newSum=0,stepSum=0,snapshotSum=0,sampleSum=0;unsigned frames=0,steps=0,peakMoving=0;size_t riderOld=0,riderNew=0,oldDraws=0,newDraws=0;
 auto render=[&](bool legacy,View::RenderSortStats& st){std::memset(data,0,bytes);auto t=clock::now();v.render(dc,w,h,legacy,&st);GdiFlush();return std::chrono::duration<double,std::milli>(clock::now()-t).count();};
 auto compare=[&](bool timed){
   View::RenderSortStats old{},now{};double a=0,b=0;
   // Alternate timed order to reduce systematic cache/warmth bias.
   if(frames%2==0){a=render(true,old);std::memcpy(reference.data(),data,bytes);b=render(false,now);}
   else {b=render(false,now);std::memcpy(reference.data(),data,bytes);a=render(true,old);}
   test(std::memcmp(reference.data(),data,bytes)==0,"full DIB pixels byte-identical");
   test(old.total==now.total&&old.sorted==old.total&&now.sorted==now.drawn+now.covered&&now.sorted==old.drawn,"identical visible draw stock");
   if(v.camera==Camera::Rider){riderOld+=old.sorted;riderNew+=now.sorted;}
   if(timed){oldSum+=a;newSum+=b;++frames;}oldDraws+=old.drawn;newDraws+=now.drawn;
   std::printf("t=%u camera=%d stock=%zu sorted=%zu/%zu draw=%zu/%zu old_ms=%.3f new_ms=%.3f moving=%u\n",v.ride->frame().ticks,int(v.camera),old.total,old.sorted,now.sorted,old.drawn,now.drawn,a,b,v.ride->frame().movingPowder);
 };
 v.ride=std::make_unique<screefall::Ride>(true,true,Course::WhiteoutGrand,Profile::FlowCarve);
 const auto stock=v.ride->frame().sampledTotal,snow=v.ride->frame().snowCount;
 for(int camera=0;camera<3;++camera){v.camera=Camera(camera);compare(false);}
 v.key(VK_SPACE,true);v.key(VK_SPACE,false);v.brake=true;
 for(unsigned i=0;i<180&&v.ride->frame().result==Result::Riding;++i){
   auto f=v.ride->frame();v.left=f.board.z+.45f*f.lateral>.12f;v.right=f.board.z+.45f*f.lateral<-.12f;v.flat=!(v.left||v.right);v.straighten=v.flat;v.brake=i<100;
   v.step();const auto& g=v.ride->frame();peakMoving=std::max(peakMoving,g.movingPowder);
   if(i>=100&&i<124){stepSum+=g.stepCallMs;snapshotSum+=g.snapshotMs;sampleSum+=g.sampleMs;++steps;v.camera=Camera::Rider;compare(true);}
 }
 for(int camera=0;camera<3;++camera){v.camera=Camera(camera);compare(false);}
 const auto& end=v.ride->frame();unsigned nonfinite=0;for(const auto& p:v.ride->particles())nonfinite+=!(std::isfinite(p.position.x)&&std::isfinite(p.position.y)&&std::isfinite(p.position.z));
 test(steps==24&&frames==24&&end.ticks==180&&end.result==Result::Riding,"24 continuous paired moving-tick renders, ordinary simulation");
 test(peakMoving>1000&&end.sampledTotal==stock&&end.snowCount==snow&&nonfinite==0,"real moving powder and exact finite stock");
 test(riderNew<riderOld,"rider culls genuine offscreen stock before sort");
 test(newDraws<oldDraws,"exact fully overwritten ellipses removed");
 std::printf("all matched draw totals %zu -> %zu\n",oldDraws,newDraws);
 std::printf("continuous paired render mean legacy=%.3f ms candidate=%.3f ms, native step call=%.3f ms snapshot=%.3f ms sample=%.3f ms; rider sorted totals %zu -> %zu, peak moving=%u, ticks=%u, %u checks %u failed\n",oldSum/std::max(1u,frames),newSum/std::max(1u,frames),stepSum/std::max(1u,steps),snapshotSum/std::max(1u,steps),sampleSum/std::max(1u,steps),riderOld,riderNew,peakMoving,end.ticks,checks,fail);
 v.key('R',true);test(v.ride->frame().ticks==0&&v.ride->frame().sampledTotal==stock&&v.ride->frame().snowCount==snow,"reset preserves stock");
 SelectObject(dc,previous);DeleteObject(bmp);DeleteDC(dc);std::printf("final %u checks %u failed\n",checks,fail);return fail?1:0;
}
// Compare ONLY the new footprint selection against the exact predecessor hash,
 // on actual live broad-camera GDI drawing. Do not replay Rider or other courses.
int footprintWitness(std::filesystem::path){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::WhiteoutGrand,Profile::FlowCarve);
 constexpr int w=1120,h=760;const size_t bytes=size_t(w)*h*4;
 BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
 auto dc=CreateCompatibleDC(nullptr);void* data=nullptr;auto bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&data,nullptr,0);
 if(!dc||!bmp||!data){if(bmp)DeleteObject(bmp);if(dc)DeleteDC(dc);return 2;}
 auto previous=SelectObject(dc,bmp);std::vector<unsigned char> reference(bytes);
 unsigned n=0,bad=0,peak=0;
 auto test=[&](bool pass,const char* msg){++n;if(!pass){++bad;std::fprintf(stderr,"FAIL %s\n",msg);}};
 const auto stock=v.ride->frame().sampledTotal,powder=v.ride->frame().snowCount;
 auto compare=[&](Camera cam){
  v.camera=cam;
  View::RenderSortStats old{},now{};
  auto render=[&](bool hash,View::RenderSortStats& st){std::memset(data,0,bytes);auto start=std::chrono::steady_clock::now();v.render(dc,w,h,false,&st,hash);GdiFlush();return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
  double a=0,b=0;
  for(int repeat=0;repeat<3;++repeat){
   if(repeat%2==0){a+=render(true,old);std::memcpy(reference.data(),data,bytes);b+=render(false,now);}
   else{b+=render(false,now);std::memcpy(reference.data(),data,bytes);a+=render(true,old);}
   test(std::memcmp(reference.data(),data,bytes)==0,"exact predecessor hash versus dense full DIB");
   test(old.total==now.total&&old.sorted==now.sorted&&old.covered==now.covered&&old.drawn==now.drawn&&now.covered>0,"same sorted, covered and drawn particles");
  }
  std::printf("tick=%u camera=%d stock=%zu covered=%zu old_hash_ms=%.3f dense_ms=%.3f\n",v.ride->frame().ticks,int(cam),now.total,now.covered,a/3,b/3);
 };
 compare(Camera::Overview);compare(Camera::Plan);
 v.key(VK_SPACE,true);v.key(VK_SPACE,false);
 for(unsigned i=0;i<180&&v.ride->frame().result==Result::Riding;++i){
  auto f=v.ride->frame();v.left=f.board.z+.45f*f.lateral>.12f;v.right=f.board.z+.45f*f.lateral<-.12f;v.flat=!(v.left||v.right);v.straighten=v.flat;v.brake=i<100;v.step();
  peak=std::max(peak,v.ride->frame().movingPowder);
 }
 compare(Camera::Overview);compare(Camera::Plan);
 const auto f=v.ride->frame();
 unsigned nonfinite=0;for(const auto&p:v.ride->particles())nonfinite+=!(std::isfinite(p.position.x)&&std::isfinite(p.position.y)&&std::isfinite(p.position.z));
 test(f.ticks==180&&f.result==Result::Riding&&peak>1000&&f.sampledTotal==stock&&f.snowCount==powder&&!nonfinite,"unchanged live finite native stock");
 std::printf("native stock %u powder %u peak moving %u; %u checks %u failed\n",stock,powder,peak,n,bad);
 SelectObject(dc,previous);DeleteObject(bmp);DeleteDC(dc);return bad?1:0;
}
int stampWitness(std::filesystem::path){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::WhiteoutGrand,Profile::FlowCarve);
 constexpr int w=1120,h=760;const size_t bytes=size_t(w)*h*4;
 BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
 auto dc=CreateCompatibleDC(nullptr);void* data=nullptr;auto bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&data,nullptr,0);
 if(!dc||!bmp||!data){if(bmp)DeleteObject(bmp);if(dc)DeleteDC(dc);return 2;}
 auto previous=SelectObject(dc,bmp);std::vector<unsigned char> reference(bytes);
 unsigned n=0,bad=0,peak=0;
 auto test=[&](bool pass,const char* msg){++n;if(!pass){++bad;std::fprintf(stderr,"FAIL %s\n",msg);}};
 const auto stock=v.ride->frame().sampledTotal,powder=v.ride->frame().snowCount;
 auto compare=[&](Camera cam){
  v.camera=cam;
  View::RenderSortStats old{},now{};
  auto render=[&](bool hash,View::RenderSortStats& st){std::memset(data,0,bytes);auto start=std::chrono::steady_clock::now();v.render(dc,w,h,false,&st,false,hash?nullptr:static_cast<uint32_t*>(data));GdiFlush();return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
  double a=0,b=0;
  for(int repeat=0;repeat<3;++repeat){
   if(repeat%2==0){a+=render(true,old);std::memcpy(reference.data(),data,bytes);b+=render(false,now);}
   else{b+=render(false,now);std::memcpy(reference.data(),data,bytes);a+=render(true,old);}
   test(std::memcmp(reference.data(),data,bytes)==0,"exact predecessor GDI versus stamped full DIB");
   test(old.total==now.total&&old.sorted==now.sorted&&old.covered==now.covered&&old.drawn==now.drawn&&(cam==Camera::Rider||now.covered>0),"same sorted, covered and drawn particles");
  }
  test(!old.stamped&&now.stamped==(cam!=Camera::Rider),"production stamp enabled exclusively for broad DIB views");
  std::printf("tick=%u camera=%d stock=%zu covered=%zu old_gdi_ms=%.3f stamp_ms=%.3f\n",v.ride->frame().ticks,int(cam),now.total,now.covered,a/3,b/3);
 };
 compare(Camera::Overview);compare(Camera::Plan);
 v.key(VK_SPACE,true);v.key(VK_SPACE,false);
 for(unsigned i=0;i<180&&v.ride->frame().result==Result::Riding;++i){
  auto f=v.ride->frame();v.left=f.board.z+.45f*f.lateral>.12f;v.right=f.board.z+.45f*f.lateral<-.12f;v.flat=!(v.left||v.right);v.straighten=v.flat;v.brake=i<100;v.step();
  peak=std::max(peak,v.ride->frame().movingPowder);
 }
 compare(Camera::Overview);compare(Camera::Plan);compare(Camera::Rider);
 const auto f=v.ride->frame();
 unsigned nonfinite=0;for(const auto&p:v.ride->particles())nonfinite+=!(std::isfinite(p.position.x)&&std::isfinite(p.position.y)&&std::isfinite(p.position.z));
 test(f.ticks==180&&f.result==Result::Riding&&peak>1000&&f.sampledTotal==stock&&f.snowCount==powder&&!nonfinite,"unchanged live finite native stock");
 std::printf("native stock %u powder %u peak moving %u; %u checks %u failed\n",stock,powder,peak,n,bad);
 SelectObject(dc,previous);DeleteObject(bmp);DeleteDC(dc);return bad?1:0;
}
// Native profile witness through the ordinary shared key handler, not OS input.
int carveWitness(std::filesystem::path dir){
 std::filesystem::create_directories(dir);View v;v.ride=std::make_unique<screefall::Ride>();
 unsigned checks=0,bad=0;auto test=[&](bool ok,const char* t){++checks;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",t);}};
 test(v.ride->profile()==Profile::Reference,"reference default at core entry");
 v.key('M',true);test(v.ride->profile()==Profile::FlowCarve&&v.ride->frame().result==Result::Ready,"profile selection uses ready reset");
 const auto start=v.ride->frame();
 test(start.snowCount==2544&&start.authoredFree==2544&&start.sampledTotal==start.authoredFree+start.authoredPinned,"real stock versus authored fixed/held grains");
 // Match two permanent board points across native snapshots to prove pose rotation.
 unsigned a=0,b=0;float left=9e9f,right=-9e9f;bool found=false;
 for(auto& p:v.ride->particles())if(p.material==3&&std::abs(p.position.z-start.board.z)<.012f){
  found=true;if(p.position.x<left){left=p.position.x;a=p.id;}if(p.position.x>right){right=p.position.x;b=p.id;}
 }
 auto span=[&](){float az=0,bz=0;bool hasA=false,hasB=false;for(auto& p:v.ride->particles()){if(p.id==a){az=p.position.z;hasA=true;}if(p.id==b){bz=p.position.z;hasB=true;}}return hasA&&hasB?bz-az:999.f;};
 const float before=span();
 test(found&&a!=b&&std::abs(before)<.01f,"board end grain IDs actually observed");
 v.key(VK_SPACE,true);v.key(VK_SPACE,false);v.key('A',true);
 float maxSupport=0,localPeak=0,flowPeak=0,bodySpeed=0,stepMs=0,snapshotMs=0,sampleMs=0,gpuPeak=0;
 unsigned movingPeak=0,awakePeak=0,samples=0;bool captured=false,flatAssert=false,airContinuity=false;
 while(v.ride->frame().result==Result::Riding&&v.ride->frame().ticks<600){
  const auto previous=v.ride->frame();
  if(previous.ticks==24){test(previous.heading<-.25f&&std::abs(span()-before)>.075f,"actual pinned board grains changed yaw");v.key('A',false);v.key('Q',true);}
  if(previous.ticks==50){v.key('Q',false);v.key('W',true);}
  if(previous.ticks==60){test(previous.edge<=.13f,"flat-edge command changes real movement response state");flatAssert=true;v.key('W',false);}
  if(previous.ticks==66){v.key(VK_SPACE,true);v.key(VK_SPACE,false);}
  if(previous.ticks==70){v.key('D',true);v.key('S',true);}
  if(previous.ticks==78){v.key('D',false);v.key('S',false);v.key('Q',true);}
  if(previous.ticks==103){v.key('Q',false);}
  v.step();const auto f=v.ride->frame();
  if(previous.airborne&&f.airborne&&previous.ticks>=70&&previous.ticks<78)
    airContinuity=airContinuity||(std::abs(f.speed-previous.speed)<1e-5f&&std::abs(f.lateral-previous.lateral)<1e-5f&&f.carrierX==0&&f.carrierZ==0);
  maxSupport=std::max(maxSupport,f.support);localPeak=std::max(localPeak,f.localSnow);flowPeak=std::max(flowPeak,f.flow);
  bodySpeed=std::max(bodySpeed,f.planarSpeed);movingPeak=std::max(movingPeak,f.movingPowder);awakePeak=std::max(awakePeak,f.solverAwake);
  gpuPeak=std::max(gpuPeak,f.solverGpuMs);stepMs+=f.stepCallMs;snapshotMs+=f.snapshotMs;sampleMs+=f.sampleMs;++samples;
  if(!captured&&f.ticks>=30&&v.surfing()){v.camera=Camera::Rider;captured=v.save(dir/L"01-real-carve-contact.bmp");}
  if(f.ticks%20==0)std::printf("t=%u x=%.3f z=%.3f heading=%.3f vx=%.3f vz=%.3f flow=%.3f support=%.3f carrier=%.3f/%.3f moving=%u air=%d\n",f.ticks,f.board.x,f.board.z,f.heading,f.speed,f.lateral,f.flow,f.support,f.carrierX,f.carrierZ,f.movingPowder,int(f.airborne));
 }
 const auto finish=v.ride->frame();
 std::printf("carve result=%d ticks=%u x=%.3f z=%.3f maxSpeed=%.3f local=%.0f flow=%.3f support=%.3f movingPeak=%u awakeReportedPeak=%u laggedGpuPeakMs=%.3f avgHostStepCall=%.3f avgSnapshot=%.3f avgSample=%.3f hops=%u lands=%u surf=%u contact=%u\n",int(finish.result),finish.ticks,finish.board.x,finish.board.z,bodySpeed,localPeak,flowPeak,maxSupport,movingPeak,awakePeak,gpuPeak,stepMs/std::max(1u,samples),snapshotMs/std::max(1u,samples),sampleMs/std::max(1u,samples),finish.hops,finish.landings,v.surfTicks,v.powderTicks);
 test(finish.result==Result::Finished,"new profile normal-control descent completes");
 test(flatAssert&&finish.hops==1&&finish.landings==1&&airContinuity,"airborne world momentum and one hop/landing");
 test(maxSupport>.03f&&flowPeak>.3f&&movingPeak>0&&v.surfTicks>0&&captured,"actual supported moving powder surf frame");
 unsigned nonfinite=0;for(auto& p:v.ride->particles())nonfinite+=!std::isfinite(p.position.x)||!std::isfinite(p.position.y)||!std::isfinite(p.position.z);
 test(!nonfinite&&finish.snowCount==start.snowCount,"finite native stock retained");
 test(v.save(dir/L"02-completed-carve.bmp"),"ordinary game render of outcome");
 v.key('R',true);const auto r=v.ride->frame();
 test(r.ticks==0&&r.heading==0&&r.planarSpeed==0&&r.carrierX==0&&v.surfTicks==0&&r.snowCount==start.snowCount,"exact reset clears movement and surf state");
 v.key(VK_SPACE,true);v.key(VK_SPACE,false);v.key('D',true);v.key('W',true);v.key('Q',true);
 for(int i=0;i<8;++i)v.step();v.focusLost();auto t=v.ride->frame().ticks;v.step();
 test(v.ride->frame().ticks==t&&!v.flat&&!v.straighten&&!v.right,"focus clears all new held inputs and pauses");
 v.key('P',true);test(!v.paused&&!v.flat&&!v.straighten,"resume does not reapply held actions");
 v.key('D',true);for(int i=0;i<360&&v.ride->frame().result==Result::Riding;++i)v.step();
 test(v.ride->frame().result==Result::Wipeout,"deliberate excessive edge line fails, no forced route");
 v.key('M',true);
 test(v.ride->profile()==Profile::Reference&&v.ride->frame().ticks==0&&v.ride->frame().snowCount==2544,"reference profile remains playable/resettable");
 v.key('2',true);test(v.ride->course()==Course::RidgeChute&&v.ride->frame().snowCount==3078&&v.ride->profile()==Profile::Reference,"existing Ridge start preserved");
 v.key('3',true);test(v.ride->course()==Course::Whiteout&&v.ride->frame().snowCount==7185&&v.ride->profile()==Profile::Reference,"existing Whiteout starts preserved");
 std::printf("carve witness %u checks, %u failures\n",checks,bad);return bad?1:0;
}

int skimmerWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::RidgeChute,Profile::FlowCarve);
 unsigned checks=0,bad=0;auto test=[&](bool ok,const char* t){++checks;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",t);}};
 auto boardCount=[&]{unsigned n=0;for(auto& p:v.ride->particles())n+=p.material==3;return n;};
 test(boardCount()==45,"original Flowboard has 45 real native collider grains");
 v.key('K',true);test(v.ride->profile()==Profile::Skimmer&&boardCount()==21&&v.ride->frame().snowCount==3078,"native compact board, unchanged Ridge powder");
 test(v.save(dir/L"01-skimmer-ready.bmp"),"ready capture");
 v.key(VK_SPACE,true);bool jumped=false,air=false,land=false;float peak=0,peakClosing=0;unsigned moving=0;
 for(int i=0;i<400&&v.ride->frame().result==Result::Riding;++i){
  auto g=v.ride->frame();v.straighten=true;v.flat=true;
  if(!jumped&&g.board.x>-.10f){v.key(VK_SPACE,true);jumped=true;}
  v.step();g=v.ride->frame();peak=std::max(peak,g.planarSpeed);moving=std::max(moving,g.movingPowder);
  if(g.airborne&&!air){air=true;v.camera=Camera::Rider;test(v.save(dir/L"02-skimmer-air.bmp"),"actual airborne capture");}
  if(g.landings&&!land){land=true;peakClosing=g.landingClosing;test(v.save(dir/L"03-skimmer-landing.bmp"),"actual aligned landing capture");}
  if(i%30==0)std::printf("good t=%u x=%.2f z=%.2f v=%.2f air=%d lands=%u hard=%u closing=%.2f slip=%.2f active=%u\n",g.ticks,g.board.x,g.board.z,g.planarSpeed,g.airborne,g.landings,g.hardLandings,g.landingClosing,g.landingSlip,g.movingPowder);
 }
 auto good=v.ride->frame();std::printf("aligned result=%d ticks=%u x=%.3f z=%.3f peak=%.3f landed=%u hard=%u closing=%.3f slip=%.3f stock=%u movingPeak=%u surf=%u\n",int(good.result),good.ticks,good.board.x,good.board.z,peak,good.landings,good.hardLandings,peakClosing,good.landingSlip,good.snowCount,moving,v.surfTicks);
 test(good.result==Result::Finished&&jumped&&air&&land&&!good.hardLandings,"aligned high hop lands and completes Ridge");
 test(good.snowCount==3078&&moving>0&&v.surfTicks>0,"native live powder and honest surf");
 v.key('R',true);test(v.ride->frame().landingClosing==0&&v.ride->frame().hardLandings==0&&boardCount()==21,"reset clears landing history");
 v.key(VK_SPACE,true);jumped=false;
 for(int i=0;i<400&&v.ride->frame().result==Result::Riding;++i){
  auto g=v.ride->frame();v.flat=true;v.straighten=!jumped;
  if(!jumped&&g.board.x>-.10f){v.key(VK_SPACE,true);jumped=true;}
  v.right=jumped;
  v.step();g=v.ride->frame();
  if(i%30==0)std::printf("bad t=%u x=%.2f z=%.2f air=%d hard=%u yaw=%.2f closing=%.2f slip=%.2f\n",g.ticks,g.board.x,g.board.z,g.airborne,g.hardLandings,g.heading,g.landingClosing,g.landingSlip);
 }
 auto fail=v.ride->frame();std::printf("crosswise result=%d ticks=%u hard=%u closing=%.3f slip=%.3f\n",int(fail.result),fail.ticks,fail.hardLandings,fail.landingClosing,fail.landingSlip);
 test(fail.result==Result::Wipeout&&fail.hardLandings==1,"crosswise high-impact landing fails by impact criterion, not boundary");
 test(v.save(dir/L"04-skimmer-hard-landing.bmp"),"hard landing capture");
 v.key('K',true);test(v.ride->profile()==Profile::FlowCarve&&boardCount()==45&&v.ride->frame().snowCount==3078,"restore original actual board by mode toggle");
 v.key('M',true);test(v.ride->profile()==Profile::Reference&&boardCount()==45,"Reference toggle remains compatible");
 std::printf("skimmer witness %u checks, %u failed\n",checks,bad);return bad?1:0;
}
int skimmerPowderWitness(std::filesystem::path dir){
 unsigned checks=0,bad=0;auto test=[&](bool ok,const char* t){++checks;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",t);}};
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::RidgeChute,Profile::Skimmer);
 v.key(VK_SPACE,true);bool jumped=false,landed=false;unsigned bed=0,peak=0;float flow=0,closing=0,slip=0,maxGpu=0;double stepMs=0;unsigned count=0;
 for(int i=0;i<210&&v.ride->frame().result==Result::Riding;++i){
  auto g=v.ride->frame();v.brake=!jumped&&g.board.x>-2.05f;v.flat=true;v.straighten=true;
  if(!jumped&&g.board.x>-2.15f&&g.supportSamples>=6&&g.flow>.5f&&g.localSnow>8){jumped=true;v.key(VK_SPACE,true);}
  if(jumped)v.brake=true; // airborne brake cannot inject carrier; on landing can stay in flow.
  v.step();g=v.ride->frame();peak=std::max(peak,g.movingPowder);maxGpu=std::max(maxGpu,g.solverGpuMs);stepMs+=g.stepCallMs;++count;
  if(i%15==0)std::printf("powder t=%u x=%.2f flow=%.2f local=%.0f support=%u air=%d candidate=%u land=%u hard=%u\n",g.ticks,g.board.x,g.flow,g.localSnow,g.supportSamples,g.airborne,g.landingSamples,g.landings,g.hardLandings);
  if(g.landings||g.hardLandings){bed=g.landingSamples;flow=g.flow;closing=g.landingClosing;slip=g.landingSlip;landed=true;v.camera=Camera::Rider;test(v.save(dir/L"powder-contact-landing.bmp"),"actual landing render");break;}
 }
 auto g=v.ride->frame();
 std::printf("powder landing %d jump=%d tick=%u supportSamples=%u nearFlow=%.3f closing=%.3f slip=%.3f native=%u activePeak=%u GPUmax=%.3f stepMean=%.3f\n",landed,jumped,g.ticks,bed,flow,closing,slip,g.sampledTotal,peak,maxGpu,stepMs/std::max(1u,count));
 test(jumped&&landed&&bed>=6&&flow>.5f,"landed within coherent moving native powder bed");
 test(!g.hardLandings&&g.landings==1&&g.snowCount==3078,"aligned supported landing retained stock");
 std::printf("powder landing witness %u checks, %u failed\n",checks,bad);return bad?1:0;
}


int runnersWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::RidgeChute,Profile::FlowCarve);
 unsigned n=0,bad=0;auto test=[&](bool ok,const char* why){++n;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",why);}};
 struct Witness {float yaw=0,slip=0,maxCarrier=0,minGrip=1,peakLift=0; unsigned peak=0,dual=0,one=0,samples=0,surf=0,total=0,stock=0;Vec3 matched240{};bool saw240=false;double stepMs=0,snapMs=0,sampleMs=0;unsigned turns=0;};
 auto boardCount=[](View& a){unsigned n=0;for(auto& p:a.ride->particles())n+=p.material==3;return n;};
 auto run=[&](View& a,const wchar_t* pic){
  Witness w{};w.total=a.ride->frame().sampledTotal;w.stock=a.ride->frame().snowCount;
  a.key(VK_SPACE,true);bool captured=false;
  for(int i=0;i<420&&a.ride->frame().result==Result::Riding;++i){
   a.brake=i>=55&&i<102;a.right=i>=120&&i<138;a.straighten=i>=138;a.flat=i>=55&&i<102;
   a.step();const auto& g=a.ride->frame();
   w.peak=std::max(w.peak,g.movingPowder);w.samples=std::max(w.samples,g.supportSamples);w.peakLift=std::max(w.peakLift,g.support);
   w.dual+=g.leftSupport>=3&&g.rightSupport>=3;w.one+=g.supportSamples>=6&&std::min(g.leftSupport,g.rightSupport)==0;
   w.minGrip=std::min(w.minGrip,g.supportGrip);w.maxCarrier=std::max(w.maxCarrier,std::hypot(g.carrierX,g.carrierZ));
   if(i==137){w.yaw=g.heading;w.slip=g.slip;} if(g.ticks==240){w.matched240=g.board;w.saw240=true;} w.stepMs+=g.stepCallMs;w.snapMs+=g.snapshotMs;w.sampleMs+=g.sampleMs;++w.turns;
   if(pic&&!captured&&a.surfing()&&g.supportSamples>=6){captured=true;a.camera=Camera::Rider;test(a.save(dir/pic),"native moving contact render");}
   if(i%30==0)std::printf(" t=%u x=%.3f z=%.3f yaw=%.3f slip=%.3f support=%u L/R=%u/%u grip=%.3f flow=%.3f carrier=%.3f/%.3f surf=%u\n",g.ticks,g.board.x,g.board.z,g.heading,g.slip,g.supportSamples,g.leftSupport,g.rightSupport,g.supportGrip,g.flow,g.carrierX,g.carrierZ,a.surfTicks);
  }
  const auto& g=a.ride->frame();w.surf=a.surfTicks;
  unsigned invalid=0;for(const auto& grain:a.ride->particles())invalid+=!(std::isfinite(grain.position.x)&&std::isfinite(grain.position.y)&&std::isfinite(grain.position.z));
  std::printf(" RUN profile=%d total=%u stock=%u tick=%u result=%d dual=%u one=%u support=%u minGrip=%.3f lift=%.3f carrier=%.3f yaw=%.3f slip=%.3f surf=%u peakMoving=%u x=%.3f z=%.3f bad=%u\n",int(a.ride->profile()),w.total,w.stock,g.ticks,int(g.result),w.dual,w.one,w.samples,w.minGrip,w.peakLift,w.maxCarrier,w.yaw,w.slip,w.surf,w.peak,g.board.x,g.board.z,invalid);
  std::printf(" t240=(%.3f,%.3f) mean step/snap/sample=%.3f/%.3f/%.3f ms\n",w.matched240.x,w.matched240.z,w.stepMs/w.turns,w.snapMs/w.turns,w.sampleMs/w.turns); test(!invalid&&g.snowCount==3078&&g.sampledTotal==w.total,"all native stock/finiteness preserved");
  if(pic){test(captured,"one real moving powder interaction captured");test(g.result==Result::Finished,"matched ordinary control line completes");}
  return w;
 };
 test(boardCount(v)==45,"Flow Carve retained");
 v.key('J',true);test(v.ride->profile()==Profile::TwinRunner&&boardCount(v)==18,"actual twin runner geometry");
 auto start=v.ride->frame();unsigned left=0,right=0,center=0;
 for(const auto& grain:v.ride->particles())if(grain.material==3){float z=grain.position.z-start.board.z;if(z<-.1f)++left;else if(z>.1f)++right;else ++center;}
 test(left==9&&right==9&&!center,"two separate nine-grain runners and center gap");
 v.camera=Camera::Rider;test(v.save(dir/L"01-twin-ready.bmp"),"twin ready render");auto twin=run(v,L"02-twin-surf.bmp");
 v.key('J',true);test(v.ride->profile()==Profile::DeepSled&&boardCount(v)==63,"actual broad sled geometry");
 v.camera=Camera::Rider;test(v.save(dir/L"03-sled-ready.bmp"),"sled ready render");auto sled=run(v,L"04-sled-surf.bmp");
 test(twin.stock==sled.stock&&sled.total-twin.total==45,"same terrain and powder stock; actual geometry differs");
 test(twin.surf>0&&sled.surf>0&&twin.maxCarrier>.1f&&sled.maxCarrier>.1f,"both rigs actual moving-bed entrainment");
 test(twin.dual>0&&twin.minGrip<.99f,"twin sees both supported rails and unequal rail grip");
 test(sled.samples>twin.samples,"broader sled detects more actual supported grains"); test(twin.yaw>sled.yaw+.05f,"matched steer window distinguishes runner and sled yaw");
 View bare;bare.ride=std::make_unique<screefall::Ride>(true,false,Course::RidgeChute,Profile::TwinRunner);
 auto control=run(bare,nullptr);test(control.maxCarrier==0,"feedback-off negative cannot receive sampled carrier velocity");
 test(twin.saw240&&control.saw240&&std::hypot(twin.matched240.x-control.matched240.x,twin.matched240.z-control.matched240.z)>.08f,"real sampled feedback changes native trajectory under matched commands");
 v.key('J',true);test(v.ride->profile()==Profile::FlowCarve&&boardCount(v)==45&&v.ride->frame().ticks==0,"return Flow Carve and reset");
 v.key('K',true);test(v.ride->profile()==Profile::Skimmer&&boardCount(v)==21,"Skimmer preserved");
 v.key('M',true);test(v.ride->profile()==Profile::Reference&&boardCount(v)==45,"Reference preserved");
 std::printf("runners witness %u checks, %u failed\n",n,bad);return bad?1:0;
}


// Same ordinary action path as gameplay; distinguish native material IDs, not proximity alone.

int authorWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::SlateBowl,Profile::FlowCarve);
 v.coursePath=dir/L"authored.course";unsigned n=0,bad=0;
 auto check=[&](bool ok,const char* name){++n;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",name);}};
 v.key(VK_F8,true);check(v.ride->draft().enabled&&v.ride->course()==Course::CrownBasin,"editor enters custom Crown");
 auto baselinePinned=v.ride->frame().authoredPinned;
 for(int i=0;i<13;++i)v.key(VK_F9,true);v.key(VK_OEM_MINUS,true);check(v.editField==13&&v.ride->draft().hill2Height<-.04f,"real editor action sets second hill");
 for(unsigned i=13;i<screefall::crownEditFields;++i)v.key(VK_F9,true);check(v.editField==0,"all editor fields cycle");
 auto d=v.ride->draft();d.hillHeight=.25f;d.hillZ=.2f;d.gateX=-3.06f;d.startX=-2.70f;d.startZ=-.25f;d.hazardRows=3;d.west=4;d.east=8;d.hill2Height=-.15f;d.hazard2Rows=2;d.startX=1.05f;d.startZ=-1.77f;v.author(d);
 check(v.ride->frame().snowCount==32*19*12,"edited native stock");
 check(v.ride->frame().authoredPinned==baselinePinned+5*7*5,"edited rock hazard is pinned native grain geometry");
 {std::stringstream invalid("SCREEFALL-COURSE 1\n5 0 99\n-3.1 -2.75 -.27\n8 .8 0\n13 13\n");auto retained=v.ride->draft();check(!screefall::readCourse(invalid,retained)&&retained.hillHeight==d.hillHeight,"invalid file does not mutate draft");}
 check(v.ride->ground(d.hillX,d.hillZ)>screefall::terrain(d.hillX,d.hillZ,Course::CrownBasin)+.24f,"edited terrain");
 check(v.ride->scene().grips[0].center.x==d.gateX&&v.ride->frame().board.x==d.startX,"actual gate and rider placement");
 check(v.ride->ground(d.hill2X,d.hill2Z)<screefall::terrain(d.hill2X,d.hill2Z,Course::CrownBasin)-.14f,"second edited terrain depression");
 {std::stringstream legacy("SCREEFALL-COURSE 1\n5 0 0\n-3.1 -2.75 -.27\n8 .8 0\n13 13\n");screefall::CourseDraft old;check(screefall::readCourse(legacy,old)&&old.hill2Height==0&&old.hazard2Rows==0,"legacy v1 course loads with inert new fields");}
 {auto overlap=d;overlap.hazard2X=d.hazardX;overlap.hazard2Z=d.hazardZ;check(!overlap.valid(),"overlapping authored rock blocks rejected");}
 auto initial=v.ride->scene().pos;auto phases=v.ride->scene().phase;
 v.key(VK_F10,true);v.key('1',true);v.key(VK_F11,true);
 check(v.ride->draft().enabled&&v.ride->scene().pos.size()==initial.size()&&v.ride->scene().phase==phases,"reload reconstructs native geometry count/identity");
 bool same=initial.size()==v.ride->scene().pos.size();if(same)for(size_t i=0;i<initial.size();++i){const auto a=initial[i],b=v.ride->scene().pos[i];same&=a.x==b.x&&a.y==b.y&&a.z==b.z;}
 check(same,"reload exact native geometry");check(v.save(dir/L"01-authored-ready.bmp"),"authored view");
 v.key(VK_SPACE,true);unsigned moving=0,miss=0,recovered=0;bool captured=false;float carrier=0;for(unsigned i=0;i<1000&&v.ride->frame().result==Result::Riding;++i){auto f=v.ride->frame();float target=f.board.x<2.25f?-1.65f:0.f,projected=f.board.z+.45f*f.lateral;v.left=projected>target+.10f;v.right=projected<target-.10f;v.flat=!(v.left||v.right);v.straighten=v.flat;v.brake=(f.board.x>2.25f&&f.board.x<3.65f&&i<320);v.step();auto g=v.ride->frame();moving=std::max(moving,g.movingPowder);carrier=std::max(carrier,g.carrierX);unsigned support=g.upperMovingSupport+g.lowerMovingSupport+g.gritMovingSupport;if(!g.airborne&&g.planarSpeed>.35f){if(g.board.z<-.95f&&support<3)++miss;if(miss>=10&&g.board.z>-.6f&&support>=6&&g.carrierX>.1f){++recovered;if(!captured){v.camera=Camera::Rider;captured=v.save(dir/L"03-authored-recovery.bmp");v.camera=Camera::Plan;}}}}
 std::printf("EDITED result=%d ticks=%u miss=%u recovered=%u carrier=%.3f\n",int(v.ride->frame().result),v.ride->frame().ticks,miss,recovered,carrier);check(v.ride->frame().result==Result::Finished&&miss>=10&&recovered>=10&&captured,"edited shoulder misses then recovers onto real moving powder");
 check(moving>100&&v.ride->frame().snowCount==32*19*12,"real edited avalanche flows and retains grains");
 check(v.save(dir/L"02-authored-live.bmp"),"live view");
 v.key('R',true);check(v.ride->draft().enabled&&v.ride->frame().ticks==0,"reset retains draft");
 std::printf("AUTHORED moving peak %u; %u checks %u failed\n",moving,n,bad);return bad?1:0;
}
// Focused native witness for the new persisted stock/launch editor; does not
// require a scripted full descent, a score, or the previous recovery route.
// Matched native shoulder input sequence, changing only the authored finish.


int workshopHistoryWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::SlateBowl,Profile::FlowCarve);
 v.coursePath=dir/L"history.course";unsigned n=0,bad=0;
 auto check=[&](bool ok,const char* name){++n;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",name);}};
 auto equal=[&](const auto& positions,const auto& phases){
  const auto& scene=v.ride->scene();if(scene.pos.size()!=positions.size()||scene.phase!=phases)return false;
  for(size_t i=0;i<positions.size();++i){const auto a=positions[i],b=scene.pos[i];if(a.x!=b.x||a.y!=b.y||a.z!=b.z)return false;}return true;
 };
 v.key(VK_F8,true);
 const auto initial=v.ride->scene().pos;const auto phase=v.ride->scene().phase;
 check(v.ride->draft().enabled&&v.undoDrafts.empty(),"fresh draft begins without history");
 v.key(VK_PRIOR,true);check(v.editField==30&&v.editGroup()==10,"previous group wraps to runnel");
 v.key(VK_NEXT,true);check(v.editField==0,"next group wraps to terrain A");
 v.key(VK_OEM_4,true);check(v.editField==35,"previous field wraps");
 v.key(VK_OEM_PLUS,true);
 const auto trench=v.ride->scene().pos;const auto trenchPhase=v.ride->scene().phase;
 check(v.ride->draft().runnelDepth>.04f&&v.undoDrafts.size()==1&&!equal(initial,phase),"runnel edit changes real native bed");
 v.key(VK_BACK,true);check(equal(initial,phase)&&v.redoDrafts.size()==1&&v.undoDrafts.empty(),"undo reconstructs original native bed exactly");
 v.key(VK_F9,true);v.key(VK_PRIOR,true);v.key(VK_F9,true);
 check(v.redoDrafts.size()==1,"field navigation preserves redo");
 v.key(VK_RETURN,true);check(equal(trench,trenchPhase)&&v.undoDrafts.size()==1&&v.redoDrafts.empty(),"redo reconstructs actual edited bed exactly");
 v.key(VK_BACK,true);
 v.editField=35;v.key(VK_OEM_MINUS,true);
 check(equal(initial,phase)&&v.redoDrafts.size()==1&&v.undoDrafts.empty(),"invalid negative cut keeps redo and native scene");
 v.editField=21;v.key(VK_OEM_MINUS,true);
 check(equal(initial,phase)&&v.redoDrafts.size()==1&&v.undoDrafts.empty(),"no-op already-disabled flag retains redo");
 v.key(VK_F12,true);v.key(VK_F11,true);
 check(equal(initial,phase)&&v.redoDrafts.size()==1&&v.undoDrafts.empty(),"missing slot refusal retains redo");
 v.key(VK_F12,true);v.key(VK_F12,true);
 v.key(VK_F8,true);check(v.redoDrafts.size()==1,"reopening Plan preserves history");
 v.key('U',true);check(v.ride->draft().west==18&&v.redoDrafts.empty()&&v.undoDrafts.size()==1&&v.ride->frame().snowCount==32*19*31,"new actual stock edit invalidates old redo");
 const auto stock=v.ride->scene().pos;const auto stockPhase=v.ride->scene().phase;
 v.key(VK_BACK,true);check(equal(initial,phase),"undo stock uses exact real original census");
 v.key(VK_RETURN,true);check(equal(stock,stockPhase),"redo stock restores actual finite grains");
 v.key(VK_F10,true);
 v.key(VK_SPACE,true);v.step();const auto live=v.ride->frame();
 v.key(VK_BACK,true);v.key(VK_RETURN,true);v.key(VK_OEM_MINUS,true);v.key('L',true);
 check(v.ride->frame().ticks==live.ticks&&v.ride->frame().result==Result::Riding&&v.ride->draft().west==18&&v.undoDrafts.size()==1,"live edits and undo refused");
 v.key('R',true);check(v.ride->frame().ticks==0&&v.undoDrafts.size()==1&&equal(stock,stockPhase),"R retries same authored geometry with history");
 v.key(VK_BACK,true);check(equal(initial,phase),"after reset editing remains reversible");
 v.key(VK_F11,true);check(equal(stock,stockPhase)&&v.undoDrafts.empty()&&v.redoDrafts.empty(),"load exact slot starts new history");
 v.key(VK_BACK,true);check(equal(stock,stockPhase),"undo cannot cross loaded-slot boundary");
 v.editField=21;v.key(VK_OEM_PLUS,true);
 v.key('L',true);const auto alt=v.ride->scene().pos;const auto altPhase=v.ride->scene().phase;
 check(v.ride->draft().alternateSelected&&v.ride->frame().board.x==v.ride->draft().alternateX&&v.undoDrafts.size()==2,"alternate launch uses actual selected board origin");
 v.key(VK_BACK,true);check(!v.ride->draft().alternateSelected&&v.ride->frame().board.x==v.ride->draft().startX,"undo launch returns physical board");
 v.key(VK_RETURN,true);check(equal(alt,altPhase)&&v.ride->draft().alternateSelected,"redo actual alternate board geometry");
 v.key(VK_BACK,true);v.key(VK_BACK,true);check(equal(stock,stockPhase)&&!v.ride->draft().alternateEnabled,"undo enabling alternate restores original native scene");
 v.editField=2;
 for(unsigned i=0;i<26;++i)v.key(i%2==0?VK_OEM_PLUS:VK_OEM_MINUS,true);
 check(v.undoDrafts.size()==v.historyLimit&&v.redoDrafts.empty()&&equal(stock,stockPhase),"24-entry cap preserves latest authored geometry");
 for(unsigned i=0;i<24;++i)v.key(VK_BACK,true);
 check(v.undoDrafts.empty()&&v.redoDrafts.size()==v.historyLimit&&equal(stock,stockPhase),"all retained entries reversible, cap drops only oldest snapshots");
 v.key(VK_BACK,true);check(equal(stock,stockPhase)&&v.redoDrafts.size()==v.historyLimit,"empty undo does not consume redo");
 v.key(VK_RETURN,true);check(v.ride->draft().hillHeight>.04f&&!equal(stock,stockPhase),"redo across bounded history reconstructs actual terrain");
 v.key('1',true);check(!v.ride->draft().enabled&&v.undoDrafts.empty()&&v.redoDrafts.empty(),"built-in selection resets authoring history");
 v.key(VK_F11,true);check(equal(stock,stockPhase),"reload after canonical switch exact");
 check(v.save(dir/L"editor-history.bmp"),"native offscreen editor drawing");
 std::printf("WORKSHOP HISTORY %u checks %u failed\n",n,bad);return bad?1:0;
}

int runnelWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::CrownBasin,Profile::FlowCarve);
 v.coursePath=dir/L"runnel.course";unsigned n=0,bad=0;
 auto test=[&](bool ok,const char* msg){++n;std::printf("%s %s\n",ok?"PASS":"FAIL",msg);if(!ok)++bad;};
 screefall::CourseDraft sample;std::ifstream input("examples/crown-diagonal-runnel.course");
 if(!screefall::readCourse(input,sample)||sample.runnelDepth!=.30f){test(false,"load actual V6 example from repo root");return 1;}
 auto census=[&](){std::array<unsigned,3> ids{};for(const auto& p:v.ride->particles())if(screefall::powderMaterial(p.material))++ids[p.material==0?0:p.material==6?1:2];return ids;};
 auto finite=[&](){for(const auto& p:v.ride->particles())if(!std::isfinite(p.position.x)||!std::isfinite(p.position.y)||!std::isfinite(p.position.z)||!std::isfinite(p.velocity.x)||!std::isfinite(p.velocity.y)||!std::isfinite(p.velocity.z))return false;
  const auto& f=v.ride->frame();return std::isfinite(f.board.x)&&std::isfinite(f.board.y)&&std::isfinite(f.board.z)&&std::isfinite(f.support)&&std::isfinite(f.carrierZ);};
 struct Slice {std::array<unsigned,5> bin{};unsigned count=0;double vz=0;};
 struct Observation {unsigned tick=0;std::array<Slice,3> slices{};};
 std::array<std::vector<Observation>,4> observations;
 std::array<std::array<unsigned,3>,4> stocks{};
 for(unsigned trial=0;trial<4;++trial){
  auto d=sample;const bool trench=trial%2==0;if(!trench)d.runnelDepth=0.f;
  if(trial>=2)d.hazardRows=d.hazard2Rows=0;
  v.key('R',true);v.author(d);
  const auto initial=v.ride->scene().pos;const auto phases=v.ride->scene().phase;stocks[trial]=census();
  v.key(VK_F10,true);v.key('1',true);v.key(VK_F11,true);
  bool same=v.ride->scene().pos.size()==initial.size()&&v.ride->scene().phase==phases;
  if(same)for(size_t i=0;i<initial.size();++i){const auto a=initial[i],b=v.ride->scene().pos[i];same&=a.x==b.x&&a.y==b.y&&a.z==b.z;}
  test(same&&v.ride->draft().runnelDepth==d.runnelDepth,"actual F10/F11 reconstructs matched V6 scene");
  test(v.save(dir/(L"ready-"+std::to_wstring(trial)+L".bmp")),"actual ready plan capture");
  v.key(VK_SPACE,true);
  bool conserved=true;unsigned moving=0;const unsigned horizon=240;
  for(unsigned i=0;i<horizon&&v.ride->frame().result==Result::Riding;++i){
   // The same open-loop held-control sequence in all four trials. No board-state steering.
   v.right=i>=60&&i<90;v.left=false;v.brake=i<45||(i>=100&&i<220);
   v.flat=!v.right;v.straighten=v.flat;v.step();
   const auto f=v.ride->frame();moving=std::max(moving,f.movingPowder);
   conserved&=finite()&&census()==stocks[trial];
   if(f.ticks%30==0){
    Observation o;o.tick=f.ticks;
    for(const auto& p:v.ride->particles())if(screefall::powderMaterial(p.material)&&p.velocity.x>.5f)
     for(unsigned j=0;j<3;++j)if(std::abs(p.position.x-(4.f+3.f*j))<.4f){
      auto& a=o.slices[j];++a.count;a.vz+=p.velocity.z;
      const int bin=std::clamp(int(std::floor((p.position.z+2.f)/.8f)),0,4);++a.bin[bin];
     }
    observations[trial].push_back(o);
    std::printf("MATCH trial=%u tick=%u board=%.4f/%.4f support=%.4f samples=%u carrierZ=%.4f moving=%u release=%u\n",trial,f.ticks,f.board.x,f.board.z,f.support,f.supportSamples,f.carrierZ,f.movingPowder,f.secondRelease);
   }
   if(f.ticks==180){v.camera=Camera::Plan;test(v.save(dir/(L"live-"+std::to_wstring(trial)+L".bmp")),"matched live plan capture");}
  }
  const auto f=v.ride->frame();
  std::printf("END trial=%u tick=%u result=%d stock=%u/%u/%u moving=%u\n",trial,f.ticks,int(f.result),stocks[trial][0],stocks[trial][1],stocks[trial][2],moving);
  test(conserved&&moving>100&&f.secondRelease,"finite native avalanche and per-material stock retained");
 }
 test(stocks[0]==stocks[1]&&stocks[0]==stocks[2]&&stocks[0]==stocks[3],"all four variants retain identical material census");
 for(unsigned pair=0;pair<2;++pair){
  const auto& a=observations[pair*2];const auto& b=observations[pair*2+1];unsigned count=0;bool changed=false;
  for(size_t i=0;i<std::min(a.size(),b.size());++i){
   if(a[i].tick!=b[i].tick)break;++count;
   for(unsigned j=0;j<3;++j){const auto& u=a[i].slices[j];const auto& w=b[i].slices[j];
    if(j>0&&u.count&&w.count&&(u.bin!=w.bin||std::abs(u.vz/u.count-w.vz/w.count)>.0001))changed=true;
    auto log=[&](const char* mode,const Slice& s){std::printf("FLOW pair=%u %s tick=%u x=%u n=%u bins=%u/%u/%u/%u/%u meanVz=%.5f\n",pair,mode,a[i].tick,4+3*j,s.count,s.bin[0],s.bin[1],s.bin[2],s.bin[3],s.bin[4],s.count?s.vz/s.count:0.);};
    log("depth",u);log("flat",w);
   }
  }
  test(count==8,"all eight observations share the full 240-tick horizon");
  test(changed,"observed changed native moving-powder distribution, not a claimed steering benefit");
 }
 // Independent practical route trial on the actual edited sample, not part of matched transport evidence.
 for(unsigned trial=0;trial<2;++trial){
  auto d=sample;if(trial)d.runnelDepth=0.f;
  v.key('R',true);v.author(d);v.key(VK_SPACE,true);
  unsigned dry=0,recovered=0;float maxCarrier=0;bool conserved=true;
  for(unsigned i=0;i<1000&&v.ride->frame().result==Result::Riding;++i){
   const auto f=v.ride->frame();const float target=f.board.x<2.25f?-1.65f:0.f,projected=f.board.z+.45f*f.lateral;
   v.left=projected>target+.10f;v.right=projected<target-.10f;v.flat=!(v.left||v.right);v.straighten=v.flat;v.brake=f.board.x>2.25f&&f.board.x<3.65f&&i<320;v.step();
   auto g=v.ride->frame();unsigned support=g.upperMovingSupport+g.lowerMovingSupport+g.gritMovingSupport;
   if(!g.airborne&&g.planarSpeed>.35f){if(g.board.z<-.95f&&support<3)++dry;if(dry>=10&&g.board.z>-.6f&&support>=6&&g.carrierX>.1f)++recovered;}
   maxCarrier=std::max(maxCarrier,g.carrierX);conserved&=finite()&&census()==stocks[0];
  }
  const auto f=v.ride->frame();
  std::printf("ROUTE trial=%u tick=%u result=%d crossZ=%.4f dry=%u recovered=%u carrierX=%.4f surf=%u\n",trial,f.ticks,int(f.result),f.finishCrossingZ,dry,recovered,maxCarrier,v.surfTicks);
  test(conserved,"independent recovery route retains finite native stock");
  test(f.result==Result::Finished&&d.finishContains(f.finishCrossingZ)&&dry>=10&&recovered>=10,"independent route recovers moving support and passes the actual authored aperture");
  v.camera=Camera::Plan;test(v.save(dir/(L"route-"+std::to_wstring(trial)+L".bmp")),"route endpoint capture");
 }
 std::printf("RUNNEL %u checks %u failures\n",n,bad);return bad?1:0;
}

int finishWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::CrownBasin,Profile::FlowCarve);
 v.coursePath=dir/L"finish.course";unsigned n=0,bad=0;
 auto test=[&](bool ok,const char* msg){++n;std::printf("%s %s\n",ok?"PASS":"FAIL",msg);if(!ok)++bad;};
 auto d=v.ride->draft();d.enabled=true;d.splitGate=true;d.finishEnabled=true;
 d.hillHeight=.15f;d.hill2Height=-.15f;d.hazardRows=3;d.hazard2Rows=2;
 d.west=8;d.east=12;d.westPad={0,20};d.eastPad={12,20};d.alternateEnabled=true;d.alternateSelected=true;
 d.finishZ=0.f;d.finishHalfWidth=.85f;v.author(d);v.key(VK_F10,true);
 auto narrow=d;narrow.finishZ=1.f;narrow.finishHalfWidth=.35f;v.author(narrow);v.key(VK_F12,true);v.key(VK_F10,true);
 auto third=d;third.finishZ=-.50f;third.finishHalfWidth=.70f;v.author(third);v.key(VK_F12,true);v.key(VK_F10,true);
 v.key(VK_F11,true);test(v.ride->draft().finishZ==third.finishZ&&v.ride->draft().finishHalfWidth==third.finishHalfWidth,"slot three retains offset aperture");
 for(unsigned trial=0;trial<2;++trial){
  v.key(VK_F12,true);v.key(VK_F11,true);auto a=v.ride->draft();
  test(a.finishEnabled&&a.finishZ==(trial?narrow.finishZ:d.finishZ)&&a.finishHalfWidth==(trial?narrow.finishHalfWidth:d.finishHalfWidth),"selected slot reconstructs its own aperture");
  const auto stock=v.ride->frame().snowCount;v.key(VK_SPACE,true);unsigned moving=0;
  for(unsigned i=0;i<1000&&v.ride->frame().result==Result::Riding;++i){
   const auto f=v.ride->frame();const float target=f.board.x<2.25f?-1.65f:0.f,projected=f.board.z+.45f*f.lateral;
   v.left=projected>target+.10f;v.right=projected<target-.10f;v.flat=!(v.left||v.right);v.straighten=v.flat;v.brake=f.board.x>2.25f&&f.board.x<3.65f&&i<320;
   v.step();moving=std::max(moving,v.ride->frame().movingPowder);
  }
  auto f=v.ride->frame();std::printf("FINISH %u ticks=%u result=%d crossZ=%.3f snow=%u moving=%u surf=%u\n",trial,f.ticks,int(f.result),f.finishCrossingZ,f.snowCount,moving,v.surfTicks);
  test(f.result==(trial?Result::MissedFinish:Result::Finished)&&a.finishContains(f.finishCrossingZ)==!trial,"actual board crossings distinguished by authored finish");
  test(stock==7600&&f.snowCount==stock&&f.secondRelease&&moving>100&&v.surfTicks>10,"finite native avalanche and moving surf retained");
  v.camera=Camera::Plan;test(v.save(dir/(trial?L"02-missed.bmp":L"01-finished.bmp")),"actual finish capture");
  v.key('R',true);
 }
 std::printf("finish witness: %u checks, %u failures\n",n,bad);return bad?1:0;
}
int splitSillWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::CrownBasin,Profile::FlowCarve);
 v.coursePath=dir/L"split.course";unsigned n=0,bad=0;
 auto test=[&](bool ok,const char* msg){++n;std::printf("%s %s\n",ok?"PASS":"FAIL",msg);if(!ok)++bad;};
 auto census=[&](){std::array<unsigned,4> c{};for(const auto& p:v.ride->particles()){
  c[0]+=p.material==0;c[1]+=p.material==6;c[2]+=p.material==7;
  c[3]+=!std::isfinite(p.position.x)||!std::isfinite(p.position.y)||!std::isfinite(p.position.z);
 }return c;};
 auto blueBeyond=[&](float x,bool moving){unsigned count=0;for(const auto& p:v.ride->particles())
  count+=p.material==6&&p.position.x>x&&(!moving||p.velocity.x>.5f);return count;};
 v.key(VK_F8,true);for(unsigned i=0;i<24;++i)v.key(VK_F9,true);v.key(VK_OEM_PLUS,true);
 test(v.ride->draft().splitGate&&v.editField==24,"ordinary editor enables independent sill");
 auto d=v.ride->draft();d.hillHeight=.15f;d.hill2Height=-.15f;d.hazardRows=3;d.hazard2Rows=2;
 d.west=8;d.east=12;d.westPad={0,20};d.eastPad={12,20};d.alternateEnabled=true;d.triggerX=-1.1f;d.triggerCount=40;
 v.author(d);
 const auto stocks=census();const auto initial=v.ride->scene().pos;const auto phases=v.ride->scene().phase;
 auto sameScene=[&](){bool same=initial.size()==v.ride->scene().pos.size()&&phases==v.ride->scene().phase;
  for(size_t i=0;same&&i<initial.size();++i){auto a=initial[i],b=v.ride->scene().pos[i];same=a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w;}return same;};
 test(d.valid()&&v.ride->frame().snowCount==7600&&stocks[0]>2000&&stocks[1]>3500&&stocks[3]==0,"native finite split stock census");
 test(v.ride->scene().grips.size()==3,"two independent physical gate grips");
 v.key(VK_F10,true);v.key('1',true);v.key(VK_F11,true);
 test(v.ride->draft().splitGate&&sameScene()&&census()==stocks,"actual V4 save/reload restores edited scene and independent gates");
 test(v.save(dir/L"01-split-ready.bmp"),"ready plan capture");v.paused=false;
 unsigned noDropLeak=0;for(unsigned i=0;i<60;++i){v.step();noDropLeak=std::max(noDropLeak,blueBeyond(d.gateX+.20f,false));}
 test(v.ride->frame().result==Result::Ready&&!v.ride->frame().secondRelease&&census()==stocks&&noDropLeak<=12,"ready east contained before drop");
 unsigned releaseTick=0,releaseWhite=0,preLeak=0,bluePeak=0,whitePeak=0,observations=0;bool latched=true;bool liveCapture=false;
 v.key('R',true);v.key(VK_SPACE,true);v.key(VK_OEM_MINUS,true);v.key('L',true);
 test(v.ride->draft().splitGate&&!v.ride->draft().alternateSelected&&sameScene(),"live edits and alternate switch refused without geometry change");
 for(unsigned i=0;i<420&&v.ride->frame().result==Result::Riding;++i){
  auto before=v.ride->frame();v.brake=(before.board.x<.25f&&i<230);v.left=before.board.z+.45f*before.lateral>.20f;v.right=before.board.z+.45f*before.lateral<-.05f;v.flat=!(v.left||v.right);v.straighten=v.flat;
  v.step();auto f=v.ride->frame();++observations;whitePeak=std::max(whitePeak,f.triggerStock);
  if(!releaseTick&&f.secondRelease){releaseTick=f.secondRelease;releaseWhite=before.triggerStock;}
  if(!releaseTick)preLeak=std::max(preLeak,blueBeyond(d.gateX+.20f,false));else latched&=f.secondRelease==releaseTick;
  bluePeak=std::max(bluePeak,blueBeyond(1.f,true));
  if(releaseTick&&!liveCapture&&bluePeak>100){v.camera=Camera::Plan;liveCapture=v.save(dir/L"02-split-release.bmp");}
 }
 std::printf("POSITIVE ticks=%u result=%d whitePeak=%u releaseTick=%u releaseWhitePrevious=%u preLeak=%u noDropLeak=%u blueMovingDownstreamPeak=%u stock=%u/%u/%u\n",observations,int(v.ride->frame().result),whitePeak,releaseTick,releaseWhite,preLeak,noDropLeak,bluePeak,stocks[0],stocks[1],stocks[2]);
 test(releaseTick>0&&releaseWhite>=d.triggerCount&&latched,"east opens only on measured previous-tick white threshold and stays latched");
 test(preLeak<=12,"east stock contained during actual west-only release");
 test(bluePeak>100&&census()==stocks&&liveCapture,"blue stock moves downstream after latch and material identities conserved");
 v.key('R',true);test(!v.ride->frame().secondRelease&&v.ride->frame().ticks==0&&sameScene()&&census()==stocks,"reset restores both gates and exact stock");
 // Same saved physical course's alternate shoulder launch: no special physics or timer.
 v.key('L',true);test(v.ride->draft().alternateSelected&&v.ride->frame().board.x==d.alternateX&&census()==stocks,"select actual alternate shoulder start");
 v.key(VK_SPACE,true);unsigned dry=0,recovered=0,alternateRelease=0;bool recoverCapture=false;float maxCarrier=0;
 for(unsigned i=0;i<1000&&v.ride->frame().result==Result::Riding;++i){
  const auto f=v.ride->frame();const float target=f.board.x<2.25f?-1.65f:0.f,projected=f.board.z+.45f*f.lateral;
  v.left=projected>target+.10f;v.right=projected<target-.10f;v.flat=!(v.left||v.right);v.straighten=v.flat;v.brake=f.board.x>2.25f&&f.board.x<3.65f&&i<320;
  v.step();const auto g=v.ride->frame();alternateRelease=std::max(alternateRelease,g.secondRelease);maxCarrier=std::max(maxCarrier,g.carrierX);
  const unsigned support=g.upperMovingSupport+g.lowerMovingSupport+g.gritMovingSupport;
  if(!g.airborne&&g.planarSpeed>.35f){
   if(g.board.z<-.95f&&support<3)++dry;
   if(dry>=10&&g.board.z>-.6f&&support>=6&&g.carrierX>.1f){++recovered;if(!recoverCapture){v.camera=Camera::Rider;recoverCapture=v.save(dir/L"04-shoulder-recovery.bmp");v.camera=Camera::Plan;}}
  }
 }
 auto af=v.ride->frame();
 std::printf("SHOULDER ticks=%u result=%d board=%.3f/%.3f dry=%u recovered=%u release=%u maxCarrier=%.3f\n",af.ticks,int(af.result),af.board.x,af.board.z,dry,recovered,alternateRelease,maxCarrier);
 test(af.result==Result::Finished&&dry>=10&&recovered>=10&&recoverCapture&&alternateRelease&&census()==stocks,"alternate shoulder actually finishes after a dry intercept and moving-powder recovery");
 v.key('R',true);v.key('L',true);test(!v.ride->draft().alternateSelected&&sameScene()&&census()==stocks,"return from alternate to exact primary authored scene");
 auto zero=d;zero.west=0;v.author(zero);const auto emptyWest=census();
 test(emptyWest[0]==0&&emptyWest[1]==stocks[1]&&v.ride->frame().snowCount==4560,"matched zero-west stock keeps east geometry");
 v.key(VK_SPACE,true);unsigned leak=0,negativeWhite=0,negativeRelease=0,negativeTicks=0;
 for(unsigned i=0;i<300&&v.ride->frame().result==Result::Riding;++i){
  auto f=v.ride->frame();v.brake=f.board.x<.25f&&i<230;v.left=f.board.z+.45f*f.lateral>.20f;v.right=f.board.z+.45f*f.lateral<-.05f;v.flat=!(v.left||v.right);v.straighten=v.flat;v.step();
  auto g=v.ride->frame();++negativeTicks;negativeWhite=std::max(negativeWhite,g.triggerStock);negativeRelease=std::max(negativeRelease,g.secondRelease);leak=std::max(leak,blueBeyond(d.gateX+.20f,false));
 }
 std::printf("ZERO-WEST ticks=%u result=%d whitePeak=%u release=%u eastLeak=%u stock=%u/%u/%u\n",negativeTicks,int(v.ride->frame().result),negativeWhite,negativeRelease,leak,emptyWest[0],emptyWest[1],emptyWest[2]);
 test(negativeTicks>=180&&!negativeWhite&&!negativeRelease&&leak<=12&&census()==emptyWest,"no west observation means east stays physically held");
 test(v.save(dir/L"03-split-zero-west.bmp"),"zero-west hold capture");
 std::printf("SPLIT SILL %u checks %u failures\n",n,bad);return bad?1:0;
}
int reservoirWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::CrownBasin,Profile::FlowCarve);
 v.coursePath=dir/L"reservoir.course";unsigned n=0,bad=0;
 auto check=[&](bool ok,const char* msg){++n;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",msg);}};
 v.key(VK_F8,true);
 // New stock field uses actual ordinary key handler.
 for(unsigned i=0;i<17;++i)v.key(VK_F9,true);
 v.key(VK_OEM_MINUS,true);
 check(v.ride->draft().westPad.columns==31&&v.ride->draft().eastPad.columns==32,"ordinary stock length action");
 auto d=v.ride->draft();d.west=8;d.east=13;d.westPad={0,10};d.eastPad={20,12};
 d.alternateEnabled=true;d.alternateX=1.05f;d.alternateZ=-1.77f;v.author(d);
 const unsigned count=10*19*8+12*19*13;
 auto stock=[&](){std::array<unsigned,2> counts{};for(auto& p:v.ride->particles())if(screefall::powderMaterial(p.material))++counts[p.position.z<0?0:1];return counts;};
 auto initial=v.ride->frame();check(initial.snowCount==count&&stock()[0]==1520&&stock()[1]==2964,"actual native disjoint authored stocks");
 auto phases=v.ride->scene().phase;
 v.key('L',true);check(v.ride->draft().alternateSelected&&v.ride->frame().board.x==d.alternateX&&v.ride->frame().board.z==d.alternateZ&&v.ride->scene().phase==phases,"actual alternate launch with stock identities retained");
 check(v.ride->frame().snowCount==count&&v.ride->scene().grips[0].center.x==d.gateX,"shared physical release sill");
 auto pos=v.ride->scene().pos;
 v.key(VK_F10,true);v.key('1',true);v.key(VK_F11,true);
 bool equal=v.ride->scene().pos.size()==pos.size()&&v.ride->scene().phase==phases;
 for(size_t i=0;equal&&i<pos.size();++i){auto a=pos[i],b=v.ride->scene().pos[i];equal=a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w;}
 check(equal&&v.ride->draft().alternateSelected,"actual native saved position and phase roundtrip");
 check(v.save(dir/L"01-reservoir-ready.bmp"),"ready capture");
 v.paused=false;for(int i=0;i<60;++i)v.step();
 check(v.ride->frame().result==Result::Ready&&v.ride->frame().snowCount==count&&v.ride->frame().snowPast<=initial.snowPast+10,"no-drop native containment");
 v.key(VK_SPACE,true);v.key('L',true);check(v.ride->draft().alternateSelected,"live launch toggle refused");
 unsigned peak=0;bool finite=true;for(unsigned i=0;i<300&&v.ride->frame().result==Result::Riding;++i){
  v.step();peak=std::max(peak,v.ride->frame().movingPowder);
  for(auto& p:v.ride->particles())if(!std::isfinite(p.position.x)||!std::isfinite(p.position.y)||!std::isfinite(p.position.z))finite=false;
 }
 check(finite&&peak>100&&v.ride->frame().snowCount==count,"real native release moves conserved finite grains");
 check(v.save(dir/L"02-reservoir-live.bmp"),"live capture");
 v.key('R',true);check(v.ride->draft().alternateSelected&&v.ride->frame().ticks==0&&v.ride->frame().snowCount==count&&v.ride->frame().board.x==d.alternateX,"reset keeps saved alternate and finite stocks");
 v.key('L',true);check(!v.ride->draft().alternateSelected&&v.ride->frame().board.x==d.startX,"return to primary while ready");
 std::printf("RESERVOIR stock %u moving peak %u | %u checks %u failures\n",count,peak,n,bad);return bad?1:0;
}
int stockWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::CrownBasin,Profile::FlowCarve);
 unsigned bad=0,n=0;auto test=[&](bool ok,const char* msg){++n;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",msg);}};
 auto count=[&](){std::array<unsigned,4> c{};for(auto& p:v.ride->particles()){c[0]+=p.material==0;c[1]+=p.material==6;c[2]+=p.material==7;c[3]+=!std::isfinite(p.position.x)||!std::isfinite(p.position.y)||!std::isfinite(p.position.z);}return c;};
 const auto base=v.ride->frame();const auto start=count();
 test(base.snowCount==15808,"unchanged default native stock");
 v.key('U',true);test(v.ride->crownStock().west==18&&v.ride->frame().snowCount==base.snowCount+3040,"west native rows expanded only");
 v.key('I',true);test(v.ride->frame().snowCount==2*32*19*18,"maximum both native stocks");
 for(unsigned i=0;i<70;++i)v.step();test(v.ride->frame().snowPast<=base.snowPast+12,"maximum retained by gate");
 for(unsigned i=0;i<4;++i)v.key('I',true);
 v.key('U',true);test(v.ride->crownStock().west==0&&count()[0]==0&&count()[1]==start[1],"west removed, east retained");
 const auto east=count();test(v.ride->frame().authoredPinned==base.authoredPinned,"terrain unaffected");
 v.key('L',true);test(v.ride->shoulderStart()&&count()==east,"launch choice preserves stock");
 v.key('K',true);test(count()==east,"rig change preserves stock");
 v.key('K',true);v.key('L',true);
 test(v.save(dir/L"01-east-only-ready.bmp"),"east-only ready capture");
 for(unsigned i=0;i<70;++i)v.step();
 test(v.ride->frame().snowPast<16,"sealed east-only control");
 v.key('R',true);v.key(VK_SPACE,true);
 const auto configured=v.ride->crownStock();v.key('I',true);
 test(v.ride->crownStock().east==configured.east,"live edits refused");
 unsigned downstream=0,peak=0,carrierTicks=0;float maxCarrier=0;for(unsigned i=0;i<240&&v.ride->frame().result==Result::Riding;++i){
   const auto f=v.ride->frame();v.brake=i<155;v.left=f.board.z+.45f*f.lateral>.20f;v.right=f.board.z+.45f*f.lateral<-.05f;v.flat=!(v.left||v.right);v.straighten=v.flat;v.step();auto g=v.ride->frame();carrierTicks+=g.lowerMovingSupport>=6&&g.carrierX>.1f;maxCarrier=std::max(maxCarrier,g.carrierX);unsigned passed=0;for(auto& p:v.ride->particles())passed+=p.material==6&&p.position.x>1.f&&p.velocity.x>.5f;
   downstream=std::max(downstream,passed);peak=std::max(peak,v.ride->frame().movingPowder);}
 test(downstream>100&&peak>1000&&count()==east,"actual east native flow downstream and conserved");
 test(v.save(dir/L"02-east-live.bmp"),"live capture");
 test(carrierTicks>10&&maxCarrier>.1f,"east-only stock carries rider");
 v.key('R',true);test(count()==east&&v.ride->frame().ticks==0,"reset reproduces selected finite stock");
 v.key('I',true);v.key('I',true);test(v.ride->frame().snowCount==0,"both empty control");
 v.key(VK_SPACE,true);for(unsigned i=0;i<100&&v.ride->frame().result==Result::Riding;++i)v.step();
 test(v.ride->frame().movingPowder==0&&v.ride->frame().carrierX==0&&v.ride->frame().supportSamples==0,"empty control has no artificial carrier");
 v.key('R',true);v.key('U',true);v.key('I',true);test(v.ride->frame().snowCount==2*32*19*4,"shallow native stock");
 v.key('7',true);test(count()==start,"course reselect restores canonical authoring");
 std::printf("STOCK east-only %u/%u/%u downstream peak %u moving %u | carrier ticks %u peak %.3f | %u checks, %u failed\n",east[0],east[1],east[2],downstream,peak,carrierTicks,maxCarrier,n,bad);return bad?1:0;
}

int recoveryWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::Whiteout,Profile::Reference);
 unsigned n=0,bad=0;auto test=[&](bool ok,const char* msg){++n;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",msg);}};
 v.key(VK_SPACE,true);unsigned firstLost=0,firstRejoin=0,positiveHint=0,negativeHint=0;bool lostShot=false,rejoinShot=false,hintsValid=true;
 // Different from earlier Whiteout lines: deliberately exit the upper flow to
 // the firm shelf, then wait and turn back toward the secondary moving bed.
 for(unsigned i=0;i<900&&v.ride->frame().result==Result::Riding;++i){
   const auto f=v.ride->frame();float target=!v.hasSurf?.12f:!firstLost?1.55f:f.board.x<4.f?.24f:-.48f;
   float projected=f.board.z+.20f*f.lateral;v.left=projected>target+.10f;v.right=projected<target-.10f;v.flat=!(v.left||v.right);v.straighten=v.flat;
   v.brake=firstLost&&((f.board.x<3.5f&&i<220)||(f.board.x>4.4f&&f.board.x<5.8f&&i<315));
   v.step();const auto g=v.ride->frame();
   if(g.ticks%30==0)std::printf("TRACE t=%u x=%.2f z=%.2f speed=%.2f flow=%.2f support=%u wet=%u dry=%u lost=%d rejoin=%u surf=%u\n",g.ticks,g.board.x,g.board.z,g.planarSpeed,g.flow,g.supportSamples,v.wetRun,v.dryRun,v.flowLost,v.rejoins,v.surfTicks);
   if(v.flowLost&&!firstLost){firstLost=g.ticks;v.camera=Camera::Rider;lostShot=v.save(dir/L"01-flow-lost.bmp");const auto h=v.nearbyFlow();const auto wet=v.wetRun;const auto dry=v.dryRun;v.paused=true;for(unsigned k=0;k<20;++k)v.step();test(v.ride->frame().ticks==g.ticks&&v.flowLost&&v.wetRun==wet&&v.dryRun==dry&&!v.rejoins,"pause cannot farm recovery");v.paused=false;std::printf("LOST t=%u hint=%u %.3f %.3f\n",g.ticks,h.count,h.dx,h.dz);}
   if(g.result==Result::Riding&&(!v.contact()||g.supportSamples<6)&&!g.airborne){const auto h=v.nearbyFlow();const auto msg=v.recoveryMessage();if(h.count>=8){++positiveHint;hintsValid&=msg.find(L"front")!=std::wstring::npos;}else if(!negativeHint){++negativeHint;hintsValid&=msg.find(L"no nearby")!=std::wstring::npos;}}
   if(v.rejoins&&!firstRejoin){firstRejoin=g.ticks;rejoinShot=v.save(dir/L"02-flow-rejoined.bmp");std::printf("REJOIN t=%u surf=%u support=%u flow=%.2f\n",g.ticks,v.surfTicks,g.supportSamples,g.flow);test(v.wetRun==12&&v.surfing()&&!v.flowLost&&g.supportSamples>=6,"real sustained native contact restored");}
 }
 auto g=v.ride->frame();std::printf("RECOVERY result=%d ticks=%u lost=%u rejoin=%u count=%u hints=%u/%u surf=%u powder=%u\n",int(g.result),g.ticks,firstLost,firstRejoin,v.rejoins,positiveHint,negativeHint,v.surfTicks,g.snowCount);
 test(g.result==Result::Finished&&g.lossCause==screefall::LossCause::None,"finish without false failure reason");
 test(firstLost&&firstRejoin>firstLost&&lostShot&&rejoinShot,"native flow loss and later recovered entry");
 test(positiveHint&&negativeHint&&hintsValid&&g.snowCount==7185,"finite stock and distinguished clue vs no sample");
 const auto previous=v.challenge;v.key('R',true);test(v.ride->frame().ticks==0&&!v.rejoins&&!v.flowLost&&!v.hasSurf&&v.ride->frame().lossCause==screefall::LossCause::None&&v.challenge==previous,"retry clears recovery receipt without erasing records");
 // Distinct negative: force a real side-bank failure, then keep stepping.
 v.key('1',true);v.key(VK_SPACE,true);v.key('D',true);
 for(unsigned i=0;i<480&&v.ride->frame().result==Result::Riding;++i)v.step();
 g=v.ride->frame();const auto cause=g.lossCause;std::printf("BANK result=%d t=%u z=%.3f cause=%d\n",int(g.result),g.ticks,g.board.z,int(cause));
 test(g.result==Result::Wipeout&&cause==screefall::LossCause::SideBoundary&&!v.rejoins&&v.recoveryMessage().find(L"R retry")!=std::wstring::npos,"actual terminal failure records reason, not a rejoin");
 test(v.save(dir/L"03-wipeout-reason.bmp"),"failure reason screenshot");const auto ticks=g.ticks;for(unsigned i=0;i<20;++i)v.step();test(v.ride->frame().ticks==ticks&&v.ride->frame().lossCause==cause,"terminal cause stable after extra steps");
 v.key('R',true);test(v.ride->frame().lossCause==screefall::LossCause::None,"retry clears terminal cause");
 std::printf("recovery witness %u checks, %u failed\n",n,bad);return bad?1:0;
}

int grandWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::SlateBowl,Profile::FlowCarve);v.key('8',true);
 unsigned checks=0,bad=0;auto test=[&](bool ok,const char* msg){++checks;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",msg);}};
 auto census=[&](){std::array<unsigned,4> n{};for(auto& a:v.ride->particles()){n[0]+=a.material==0;n[1]+=a.material==6;n[2]+=a.material==7;n[3]+=!std::isfinite(a.position.x)||!std::isfinite(a.position.y)||!std::isfinite(a.position.z);}return n;};
 const auto initial=v.ride->frame();const auto stock=census();const auto ledger=v.challenge;
 const auto passport=dir/(L"grand-personal-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(std::chrono::steady_clock::now().time_since_epoch().count())+L".records");
 test(v.loadLedger(passport),"isolated Grand passport loaded");
 test(v.ride->course()==Course::WhiteoutGrand&&stock==std::array<unsigned,4>{12992,7800,7920,0}&&initial.snowCount==stock[0]+stock[1]+stock[2],"three finite stock identities");
 test(v.ride->scene().grips.size()==4&&screefall::courseFinish(Course::WhiteoutGrand)-screefall::courseStart(Course::WhiteoutGrand)>25.f&&v.canonical(),"long connected standard ranked launch, four native grips");
 test(v.save(dir/L"01-grand-ready.bmp"),"ready capture");
 v.key('B',true);test(v.ledgerOpen&&v.save(dir/L"05-grand-passport.bmp"),"eight-course passport view is safe with Grand selected");v.key('B',true);
 for(unsigned i=0;i<45;++i)v.step();
 test(!v.ride->frame().secondRelease&&!v.ride->frame().thirdRelease&&v.ride->frame().snowPast<=initial.snowPast+100,"no-drop control retains upper stock and both secondary gates");
 v.key('R',true);
 v.key(VK_SPACE,true);unsigned peak=0,seenWhite=0,seenBlue=0,seenGold=0,upper=0,lower=0,grit=0,secondObserved=0,thirdObserved=0;
 bool secondShot=false,thirdShot=false;float carrier=0;double step=0,snap=0,sample=0;unsigned gpuAwake=0;
 for(unsigned i=0;i<1400&&v.ride->frame().result==Result::Riding;++i){
  auto f=v.ride->frame();
  float target=f.board.x<5.7f?.04f:f.board.x<10.f?-.85f:f.board.x<14.1f?.0f:f.board.x<19.5f?.90f:.1f;
  float projected=f.board.z+.45f*f.lateral;
  v.left=projected>target+.11f;v.right=projected<target-.11f;v.flat=!(v.left||v.right);v.straighten=v.flat;
  v.brake=(f.board.x<.1f&&i<145)||(f.board.x>6.f&&f.board.x<7.2f&&i<390)||(f.board.x>14.0f&&f.board.x<15.2f&&i<620);
  v.step();auto g=v.ride->frame();
  if(!f.secondRelease&&g.secondRelease){secondObserved=f.triggerStock;secondShot=v.save(dir/L"02-middle-opens.bmp");}
  if(!f.thirdRelease&&g.thirdRelease){thirdObserved=f.triggerStock;thirdShot=v.save(dir/L"03-lower-opens.bmp");}
  unsigned w=0,b=0,a=0;for(auto& grain:v.ride->particles()){
    if(grain.velocity.x>.5f){w+=grain.material==0&&grain.position.x>5.6f;b+=grain.material==6&&grain.position.x>13.9f;a+=grain.material==7&&grain.position.x>17.5f;}
  }
  seenWhite=std::max(seenWhite,w);seenBlue=std::max(seenBlue,b);seenGold=std::max(seenGold,a);
  if(!g.airborne&&g.planarSpeed>.35f){upper+=g.upperMovingSupport>=2;lower+=g.lowerMovingSupport>=2;grit+=g.gritMovingSupport>=2;}
  peak=std::max(peak,g.movingPowder);gpuAwake=std::max(gpuAwake,g.solverAwake);carrier=std::max(carrier,std::hypot(g.carrierX,g.carrierZ));
  step+=g.stepCallMs;snap+=g.snapshotMs;sample+=g.sampleMs;
  if(i%50==0)std::printf("GRAND TRACE t=%u x=%.2f z=%.2f speed=%.2f stock=%u trigger=%u gates=%u/%u WBG=%u/%u/%u carrier=%.2f\n",g.ticks,g.board.x,g.board.z,g.planarSpeed,g.movingPowder,g.triggerStock,g.secondRelease,g.thirdRelease,g.upperMovingSupport,g.lowerMovingSupport,g.gritMovingSupport,g.carrierX);
 }
 auto g=v.ride->frame();
 std::printf("GRAND result=%d ticks=%u x=%.3f z=%.3f total=%u stock=%u/%u/%u peak=%u awake=%u gates=%u/%u observed=%u/%u downstream=%u/%u/%u support ticks=%u/%u/%u surf=%u carrier=%.3f step=%.3f snap=%.3f sample=%.3f\n",int(g.result),g.ticks,g.board.x,g.board.z,g.sampledTotal,stock[0],stock[1],stock[2],peak,gpuAwake,g.secondRelease,g.thirdRelease,secondObserved,thirdObserved,seenWhite,seenBlue,seenGold,upper,lower,grit,v.surfTicks,carrier,step/g.ticks,snap/g.ticks,sample/g.ticks);
 test(g.result==Result::Finished,"connected Grand reached runout");
 test(g.secondRelease&&g.thirdRelease>g.secondRelease&&secondObserved>=40&&thirdObserved>=40&&secondShot&&thirdShot,"sequential native material-triggered gates");
 test(census()==stock,"all powder conserved, zero nonfinite");
 test(peak>15000&&seenWhite>100&&seenBlue>100&&seenGold>100,"large real moving stock and distinct fronts reach subsequent sectors");
 test(upper>0&&lower>0&&grit>0&&carrier>.1f&&v.surfTicks>90,"moving support on all three real stocks and sustained surf");
 const auto earned=v.record();auto expected=ledger;
 expected[unsigned(Course::WhiteoutGrand)][unsigned(Profile::FlowCarve)]={1,g.ticks,v.surfTicks,v.longest,v.earned};
 test(v.challenge==expected&&earned.medal==screefall::passportMedal(v.surfTicks,v.longest),"actual Grand finish writes only own profile record");
 View reopened;test(reopened.loadLedger(passport)&&reopened.challenge==expected,"actual Grand finish persisted and reopens");
 for(unsigned i=0;i<20;++i)v.step();test(v.challenge==expected,"terminal ticks cannot award twice");
 v.key('B',true);test(v.ledgerOpen&&v.save(dir/L"06-grand-earned-passport.bmp"),"earned Grand row rendered");v.key('B',true);
 v.camera=Camera::Overview;test(v.save(dir/L"04-grand-finish.bmp"),"finish capture");
 v.key('R',true);test(census()==stock&&v.ride->frame().ticks==0&&!v.ride->frame().secondRelease&&!v.ride->frame().thirdRelease,"reset restores all gate and stock state");
 v.key('7',true);test(v.ride->course()==Course::CrownBasin&&v.ride->frame().snowCount==15808,"original Crown remains selectable");
 std::printf("GRAND %u checks, %u failed\n",checks,bad);return bad?1:0;
}

int grandEscapeWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::WhiteoutGrand,Profile::FlowCarve);
 unsigned checks=0,bad=0;auto test=[&](bool ok,const char* msg){++checks;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",msg);}};
 auto census=[&](){std::array<unsigned,4> n{};for(const auto& a:v.ride->particles()){n[0]+=a.material==0;n[1]+=a.material==6;n[2]+=a.material==7;n[3]+=!std::isfinite(a.position.x)||!std::isfinite(a.position.y)||!std::isfinite(a.position.z);}return n;};
 const auto stock=census(); const auto initial=v.ride->frame();const auto ledger=v.challenge;
 v.key('L',true);
 test(v.ride->shoulderStart()&&!v.canonical()&&v.ride->frame().board.z>1.38f&&v.ride->frame().board.x==initial.board.x&&census()==stock,"unranked right ice apron alternative, unchanged finite stock");
 test(v.save(dir/L"01-apron-ready.bmp"),"ready capture");
 for(unsigned i=0;i<35;++i)v.step();
 test(!v.ride->frame().secondRelease&&!v.ride->frame().thirdRelease,"undropped gates remain held");
 v.key('R',true);test(v.ride->shoulderStart()&&v.ride->frame().board.z>1.38f,"reset retains alternate launch");
 v.key(VK_SPACE,true);v.key('L',true);test(v.ride->shoulderStart()&&v.ride->frame().result==Result::Riding,"mid-ride launch switch ignored");
 unsigned dry=0,peak=0;bool hop=false,air=false,land=false,landShot=false;
 for(unsigned i=0;i<1300&&v.ride->frame().result==Result::Riding;++i){
  auto f=v.ride->frame();
  const float target=f.board.x<1.0f?1.35f:f.board.x<5.7f?.04f:f.board.x<10.f?-.85f:f.board.x<14.1f?.0f:f.board.x<19.5f?.90f:.1f;
  const float projected=f.board.z+.45f*f.lateral;
  v.left=projected>target+.11f;v.right=projected<target-.11f;v.flat=!(v.left||v.right);v.straighten=v.flat;
  v.brake=(f.board.x<.1f&&i<145)||(f.board.x>6.f&&f.board.x<7.2f&&i<390)||(f.board.x>14.0f&&f.board.x<15.2f&&i<620);
  if(!hop&&f.board.x>8.0f&&f.board.x<10.f&&!f.airborne){hop=true;v.key(VK_SPACE,true);}
  v.step();const auto g=v.ride->frame();
  if(g.board.x<1.f&&g.board.z>1.0f&&g.planarSpeed>.3f&&!g.airborne&&g.upperMovingSupport+g.lowerMovingSupport+g.gritMovingSupport<3)++dry;
  if(hop&&g.hops&&g.airborne)air=true;
  if(air&&!g.airborne&&g.landings){land=true;if(!landShot)landShot=v.save(dir/L"02-landing.bmp");}
  peak=std::max(peak,g.movingPowder);
  if(i%40==0)std::printf("APRON t=%u x=%.2f z=%.2f speed=%.2f air=%d hops=%u land=%u support=%u/%u/%u\n",g.ticks,g.board.x,g.board.z,g.planarSpeed,g.airborne,g.hops,g.landings,g.upperMovingSupport,g.lowerMovingSupport,g.gritMovingSupport);
 }
 const auto g=v.ride->frame();
 std::printf("APRON result=%d loss=%d ticks=%u x=%.2f z=%.2f dry=%u hops=%u land=%u hard=%u peak=%u gates=%u/%u\n",int(g.result),int(g.lossCause),g.ticks,g.board.x,g.board.z,dry,g.hops,g.landings,g.hardLandings,peak,g.secondRelease,g.thirdRelease);
 test(dry>=10,"sustained physical ice-apron approach");
 test(hop&&air&&land&&landShot&&g.hardLandings==0,"ordinary hop and safe physical landing");
 test(g.result==Result::Finished,"alternate path reaches runout");
 test(peak>15000&&g.secondRelease&&g.thirdRelease>g.secondRelease&&census()==stock,"all stocks and downstream releases preserved");
 test(v.challenge==ledger,"free-ride passport remains untouched");
 test(v.grandTransfer.completed()&&v.grandTransfer.whiteTick()<v.grandTransfer.hopTick()&&
      v.grandTransfer.hopTick()<v.grandTransfer.blueTick()&&v.grandTransfer.blueTick()<v.grandTransfer.goldTick()&&
      v.grandTransfer.finishTick()==g.ticks,"actual native white-hop-blue-gold-intact Grand transfer completed");
 test(v.save(dir/L"03-apron-finish.bmp"),"finish capture");
 v.key('8',true);test(!v.ride->shoulderStart()&&v.ride->frame().board.z==initial.board.z&&census()==stock,"reselect Grand restores central start");
 test(v.grandTransfer.stage()==screefall::GrandTransferStage::White&&!v.grandTransfer.whiteTick(),"ordinary course selection clears transfer");
 std::printf("APRON %u checks, %u failed\n",checks,bad);return bad?1:0;
}

int crownWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::SlateBowl,Profile::FlowCarve);v.key('7',true);
 unsigned checks=0,bad=0;auto test=[&](bool ok,const char* msg){++checks;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",msg);}};
 auto census=[&](){std::array<unsigned,4> n{};for(auto& a:v.ride->particles()){n[0]+=a.material==0;n[1]+=a.material==6;n[2]+=a.material==7;n[3]+=!std::isfinite(a.position.x)||!std::isfinite(a.position.y)||!std::isfinite(a.position.z);}return n;};
 const auto initial=v.ride->frame();const auto stock=census();
 test(v.ride->course()==Course::CrownBasin&&stock[0]>7000&&stock[1]>7000&&stock[2]>500&&initial.snowCount==stock[0]+stock[1]+stock[2],"seventh course and distinct finite native stock");
 test(v.save(dir/L"01-crown-ready.bmp"),"ready capture");
 for(unsigned i=0;i<70;++i)v.step();
 test(v.ride->frame().snowPast<=initial.snowPast+12,"no-drop control contains both fronts");
 v.key('R',true);
 auto run=[&](bool shoulder,bool feedback){
  if(!feedback)v.ride=std::make_unique<screefall::Ride>(true,false,Course::CrownBasin,Profile::FlowCarve);
  if(shoulder){v.key('L',true);test(v.ride->shoulderStart()&&v.ride->frame().board.z< -1.6f&&census()==stock,"alternate physical shoulder launch, same stocks");}
  v.key(VK_SPACE,true);unsigned mixed=0,grit=0,peak=0,miss=0,recovered=0,upper=0,lower=0;
  unsigned westCenter=0,eastCenter=0,westRunout=0,eastRunout=0;bool recoveredShot=false,mixedShot=false;float carrier=0,peakGpu=0;
  double step=0,snap=0,sample=0;
  for(unsigned i=0;i<1000&&v.ride->frame().result==Result::Riding;++i){
   auto f=v.ride->frame();float target=shoulder&&f.board.x<2.25f?-1.65f:0.f;
   float projected=f.board.z+.45f*f.lateral;
   v.left=projected>target+.10f;v.right=projected<target-.10f;v.flat=!(v.left||v.right);v.straighten=v.flat;
   v.brake=(f.board.x<.1f&&i<155)||(shoulder&&f.board.x>2.25f&&f.board.x<3.65f&&i<320);
   v.step();auto g=v.ride->frame();
   if(!g.airborne&&g.planarSpeed>.35f){
    upper+=g.upperMovingSupport>=6;lower+=g.lowerMovingSupport>=6;
    if(g.gritMovingSupport>0)++grit;
    if(g.upperMovingSupport>=2&&g.lowerMovingSupport>=2){++mixed;if(feedback&&!shoulder&&!mixedShot){v.camera=Camera::Rider;mixedShot=v.save(dir/L"02-crown-mixed.bmp");v.camera=Camera::Overview;}}
    if(shoulder&&g.board.z<-.95f&&g.upperMovingSupport+g.lowerMovingSupport+g.gritMovingSupport<3)++miss;
    if(shoulder&&miss>=10&&g.board.z>-.6f&&g.upperMovingSupport+g.lowerMovingSupport+g.gritMovingSupport>=6&&g.carrierX>.1f){++recovered;if(feedback&&!recoveredShot){v.camera=Camera::Rider;recoveredShot=v.save(dir/L"03-crown-reenter.bmp");v.camera=Camera::Overview;}}
   }
   unsigned wc=0,ec=0,wr=0,er=0;for(auto& a:v.ride->particles()){
    bool mid=a.position.x>3.6f&&std::abs(a.position.z)<.43f&&a.velocity.x>.5f;
    wc+=mid&&a.material==0;ec+=mid&&a.material==6;
    wr+=a.position.x>10.f&&a.velocity.x>.5f&&a.material==0;
    er+=a.position.x>10.f&&a.velocity.x>.5f&&a.material==6;
   }
   westCenter=std::max(westCenter,wc);eastCenter=std::max(eastCenter,ec);westRunout=std::max(westRunout,wr);eastRunout=std::max(eastRunout,er);
   peak=std::max(peak,g.movingPowder);carrier=std::max(carrier,std::hypot(g.carrierX,g.carrierZ));peakGpu=std::max(peakGpu,g.solverGpuMs);
   step+=g.stepCallMs;snap+=g.snapshotMs;sample+=g.sampleMs;
   if(i%40==0&&feedback)std::printf("CROWN TRACE shoulder=%d t=%u x=%.2f z=%.2f speed=%.2f W/B/G=%u/%u/%u carrier=%.2f\n",shoulder,g.ticks,g.board.x,g.board.z,g.planarSpeed,g.upperMovingSupport,g.lowerMovingSupport,g.gritMovingSupport,g.carrierX);
  }
  auto g=v.ride->frame();std::printf("CROWN shoulder=%d feedback=%d result=%d ticks=%u x=%.3f z=%.3f stock=%u/%u/%u peak=%u mixed=%u grit=%u upper=%u lower=%u missed=%u recovered=%u center=%u/%u runout=%u/%u carrier=%.3f step=%.3f snap=%.3f sample=%.3f gpuPeak=%.3f\n",shoulder,feedback,int(g.result),g.ticks,g.board.x,g.board.z,stock[0],stock[1],stock[2],peak,mixed,grit,upper,lower,miss,recovered,westCenter,eastCenter,westRunout,eastRunout,carrier,step/g.ticks,snap/g.ticks,sample/g.ticks,peakGpu);
  test(census()==stock,"all three identities conserved, no nonfinite");
  if(feedback&&!shoulder){
   test(g.result==Result::Finished,"central confluence finish");test(westCenter>100&&eastCenter>100&&westRunout>20&&eastRunout>20,"both advancing fronts converge and independently reach runout");
   test(mixed>10&&grit>10&&carrier>.1f&&mixedShot,"genuine mixed moving support and grit contact");
   test(v.save(dir/L"04-crown-finish.bmp"),"runout capture");
  }else if(feedback){test(g.result==Result::Finished,"shoulder recovery finish");test(miss>=10&&recovered>=10&&recoveredShot,"physical dry miss and later moving-flow recovery");}
  else test(carrier==0,"feedback-disabled control has zero native carrier");
 };
 run(false,true);v.key('R',true);test(census()==stock&&v.ride->frame().ticks==0,"reset restores stocks and gate");run(true,true);run(false,false);
 v.key('6',true);test(v.ride->course()==Course::RiftCrossing&&v.ride->frame().snowCount==14552,"previous Rift preserved");
 std::printf("CROWN %u checks, %u failed\n",checks,bad);return bad?1:0;
}

int riftWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::SlateBowl,Profile::FlowCarve);v.key('6',true);
 unsigned checks=0,bad=0;auto test=[&](bool ok,const char* msg){++checks;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",msg);}};
 const auto initial=v.ride->frame();
 unsigned white=0,blue=0;for(const auto& a:v.ride->particles()){white+=a.material==0;blue+=a.material==6;}
 test(v.ride->course()==Course::RiftCrossing&&white==8832&&blue==5720&&initial.snowCount==white+blue,"sixth course and independent native stocks");
 test(v.save(dir/L"01-rift-ready.bmp"),"ready capture");
 for(int i=0;i<90;++i)v.step();
 test(!v.ride->frame().secondRelease&&!v.ride->frame().triggerStock,"no-drop control holds lower gate");
 v.key('R',true);
 auto run=[&](bool transfer,bool feedback){
  if(!feedback)v.ride=std::make_unique<screefall::Ride>(true,false,Course::RiftCrossing,Profile::FlowCarve);
  v.key(VK_SPACE,true);unsigned upperTicks=0,lowerTicks=0,peak=0,lowerDown=0,upperLast=0,lowerFirst=0;
  unsigned crest=0,landingFar=0,airStart=0,blueSolo=0;bool capturedBlue=false;float peakCarrier=0,peakGpu=0;double step=0,snap=0,sample=0;
  for(unsigned i=0;i<900&&v.ride->frame().result==Result::Riding;++i){
   auto f=v.ride->frame();
   const float target=transfer?(f.board.x>4.55f?.91f:f.board.x>1.2f?-.12f:-.32f):-.67f,projected=f.board.z+.45f*f.lateral;
   v.left=projected>target+.10f;v.right=projected<target-.10f;
   v.flat=!(v.left||v.right);v.straighten=v.flat;
   v.brake=(f.board.x<.35f&&i<140)||(f.board.x>4.65f&&f.board.x<5.65f&&i<295);
   if(transfer&&f.board.x>4.9f&&f.lateral>.30f&&f.board.z>-.17f&&f.board.z<-.025f&&!f.hops)v.hop=true;
   v.step();auto g=v.ride->frame();
   if(!g.airborne&&g.upperMovingSupport>=6&&g.planarSpeed>.35f){++upperTicks;upperLast=g.ticks;}
   if(!g.airborne&&g.lowerMovingSupport>=6&&g.planarSpeed>.35f){++lowerTicks;if(!lowerFirst)lowerFirst=g.ticks;}
   if(g.airborne&&!airStart){airStart=g.ticks;if(feedback&&transfer)v.save(dir/L"03-rift-hop.bmp");}
   if(g.airborne&&f.board.z<0.f&&g.board.z>=0.f&&g.board.x>1.25f&&g.board.x<8.8f&&g.board.y>screefall::terrain(g.board.x,g.board.z,Course::RiftCrossing)+.16f)crest=g.ticks;
   if(f.airborne&&!g.airborne&&g.board.z>0.f)landingFar=g.ticks;
   if(feedback&&transfer&&!g.airborne&&g.lowerMovingSupport>=6&&g.upperMovingSupport==0&&g.planarSpeed>.35f&&g.carrierX>.1f){
    ++blueSolo;
    if(!capturedBlue){v.camera=Camera::Rider;capturedBlue=v.save(dir/L"04-rift-blue-surf.bmp");v.camera=Camera::Overview;}
   }
   peak=std::max(peak,g.movingPowder);peakCarrier=std::max(peakCarrier,std::hypot(g.carrierX,g.carrierZ));peakGpu=std::max(peakGpu,g.solverGpuMs);
   step+=g.stepCallMs;snap+=g.snapshotMs;sample+=g.sampleMs;
   unsigned down=0;for(const auto& a:v.ride->particles())if(a.material==6&&a.position.x>4.9f&&a.velocity.x>.5f)++down;
   lowerDown=std::max(lowerDown,down);
   if(i%45==0&&feedback)std::printf("TRACE transfer=%d t=%u x=%.2f z=%.2f lat=%.2f speed=%.2f upper=%u lower=%u flow=%.2f rel=%u air=%d\n",transfer,g.ticks,g.board.x,g.board.z,g.lateral,g.planarSpeed,g.upperMovingSupport,g.lowerMovingSupport,g.flow,g.secondRelease,g.airborne);
  }
  auto g=v.ride->frame();unsigned aw=0,ab=0,nonfinite=0;for(const auto& a:v.ride->particles()){aw+=a.material==0;ab+=a.material==6;nonfinite+=!std::isfinite(a.position.x)||!std::isfinite(a.position.y)||!std::isfinite(a.position.z);}
  std::printf("RIFT transfer=%d feedback=%d result=%d ticks=%u x=%.3f z=%.3f stock=%u/%u peak=%u release=%u lowerDown=%u upperTicks=%u upperLast=%u lowerTicks=%u lowerFirst=%u hop=%u crest=%u landing=%u blueSoloCarrierTicks=%u carrier=%.3f gpuPeak=%.3f step=%.3f snap=%.3f sample=%.3f nonfinite=%u\n",transfer,feedback,int(g.result),g.ticks,g.board.x,g.board.z,aw,ab,peak,g.secondRelease,lowerDown,upperTicks,upperLast,lowerTicks,lowerFirst,airStart,crest,landingFar,blueSolo,peakCarrier,peakGpu,step/g.ticks,snap/g.ticks,sample/g.ticks,nonfinite);
  test(aw==white&&ab==blue&&!nonfinite,"both powder identities conserved");
  if(feedback&&transfer){
   test(g.result==Result::Finished,"crossing finish");
   test(g.secondRelease&&lowerDown>100,"native upper trigger subsequently releases lower stock");
   test(upperTicks>15&&lowerTicks>15&&lowerFirst>0&&lowerFirst>airStart,"distinct moving supports before and after hop");
   test(airStart&&crest>airStart&&landingFar>=crest,"airborne ridge crossing and far-side landing");
   test(peakCarrier>.1f&&blueSolo>15&&capturedBlue,"actual lower-only moving support with nonzero carrier contribution and rendered capture");
   test(v.save(dir/L"05-rift-finish.bmp"),"crossing finish capture");
  }else if(feedback){test(g.result==Result::Finished,"separate left escape finish");test(upperTicks>15&&lowerTicks<8&&!g.hops,"escape does not transfer onto lower moving support");}
  else test(peakCarrier==0,"matched feedback-disabled control does not inject native carrier");
 };
 run(true,true);v.key('R',true);test(!v.ride->frame().secondRelease&&v.ride->frame().snowCount==initial.snowCount,"retry resets gates and stocks");
 run(false,true);run(true,false);
 v.key('5',true);test(v.ride->course()==Course::BlackNeedle&&v.ride->frame().snowCount==16194,"prior course preserved");
 std::printf("RIFT %u checks, %u failed\n",checks,bad);return bad?1:0;
}

int needleWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::SlateBowl,Profile::FlowCarve);v.key('5',true);
 unsigned n=0,bad=0;auto test=[&](bool ok,const char* what){++n;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",what);}};
 auto init=v.ride->frame();test(v.ride->course()==Course::BlackNeedle&&init.snowCount==16194,"select monumental 5 and exact two native stocks");
 test(v.save(dir/L"01-needle-ready.bmp"),"ready frame");
 for(unsigned i=0;i<90;++i)v.step();
 auto held=v.ride->frame();std::printf("NEEDLE closed travel=%.3f past=%u trigger=%u release=%u moving=%u\n",held.snowTravel,held.snowPast,held.triggerStock,held.secondRelease,held.movingPowder);test(v.save(dir/L"01b-needle-held.bmp"),"held capture");test(!held.secondRelease&&held.triggerStock==0&&held.snowPast<=init.snowPast+11,"closed gate retains over 99.9% upper powder and does not trip lower gate");
 v.key('R',true);v.key(VK_SPACE,true);
 unsigned peak=0,peakTrigger=0,lateMov=0,throatContact=0,runoutSurf=0,maxLocal=0;
 bool savedContact=false,savedRelease=false,savedHop=false,savedThroat=false;
 float maxFlow=0,maxSupport=0,maxSpeed=0,maxGpu=0;double step=0,snap=0,sample=0;
 for(unsigned i=0;i<850&&v.ride->frame().result==Result::Riding;++i){
  auto f=v.ride->frame();
  const float target=f.board.x<2.3f?-.02f:f.board.x<4.45f?.12f:f.board.x<7.5f?-.62f:-.32f;
  const float projected=f.board.z+.45f*f.lateral;
  v.left=projected>target+.10f;v.right=projected<target-.10f;v.flat=!(v.left||v.right);v.straighten=v.flat;
  v.brake=(f.board.x<.3f&&i<130)||(f.board.x>4.6f&&f.board.x<6.25f&&i<330);
  if(f.board.x>8.1f&&!f.hops)v.hop=true;
  v.step();f=v.ride->frame();
  peak=std::max(peak,f.movingPowder);peakTrigger=std::max(peakTrigger,f.triggerStock);maxLocal=std::max(maxLocal,unsigned(f.localSnow));maxFlow=std::max(maxFlow,f.flow);maxSupport=std::max(maxSupport,f.support);maxSpeed=std::max(maxSpeed,f.planarSpeed);maxGpu=std::max(maxGpu,f.solverGpuMs);step+=f.stepCallMs;snap+=f.snapshotMs;sample+=f.sampleMs;
  if(f.secondRelease){
   if(!savedRelease){savedRelease=true;test(v.save(dir/L"02-needle-cornice.bmp"),"measured cornice release capture");}
   unsigned count=0;for(auto& a:v.ride->particles())count+=a.material==0&&a.position.x>5.0f&&a.velocity.x>.5f;
   lateMov=std::max(count,lateMov);
  }
  if(f.board.x>3.f&&f.board.x<8.f&&v.contact())++throatContact;
  if(f.board.x>5.2f&&f.board.x<8.f&&v.surfing()&&!savedThroat){savedThroat=true;v.camera=Camera::Rider;test(v.save(dir/L"03b-needle-throat.bmp"),"sustained throat surf capture");v.camera=Camera::Overview;}
  if(f.board.x>8.f&&v.surfing())++runoutSurf;
  if(v.surfing()&&!savedContact){savedContact=true;v.camera=Camera::Rider;test(v.save(dir/L"03-needle-surf.bmp"),"moving support rider capture");v.camera=Camera::Overview;}
  if(f.airborne&&!savedHop){savedHop=true;v.camera=Camera::Rider;test(v.save(dir/L"04-needle-air.bmp"),"airborne frame");v.camera=Camera::Overview;}
  if(i%45==0)std::printf("t=%u x=%.2f z=%.2f v=%.2f flow=%.2f support=%.3f local=%.0f moving=%u trigger=%u second=%u surf=%u\n",f.ticks,f.board.x,f.board.z,f.planarSpeed,f.flow,f.support,f.localSnow,f.movingPowder,f.triggerStock,f.secondRelease,v.surfTicks);
 }
 auto f=v.ride->frame();unsigned nonfinite=0;for(auto& a:v.ride->particles())nonfinite+=!std::isfinite(a.position.x)||!std::isfinite(a.position.y)||!std::isfinite(a.position.z);
 std::printf("NEEDLE slow result=%d tick=%u x=%.3f z=%.3f total=%u stock=%u peakMoving=%u release=%u peakTrigger=%u lateMoving=%u surf=%u throatContact=%u runoutSurf=%u maxLocal=%u maxFlow=%.3f maxSupport=%.3f speed=%.3f hops=%u lands=%u gpuMax=%.3f avgStep=%.3f avgSnap=%.3f avgSample=%.3f nonfinite=%u\n",int(f.result),f.ticks,f.board.x,f.board.z,f.sampledTotal,f.snowCount,peak,f.secondRelease,peakTrigger,lateMov,v.surfTicks,throatContact,runoutSurf,maxLocal,maxFlow,maxSupport,maxSpeed,f.hops,f.landings,maxGpu,step/f.ticks,snap/f.ticks,sample/f.ticks,nonfinite);
 test(f.result==Result::Finished,"headwall throat and runout finish");
 test(!nonfinite&&f.snowCount==init.snowCount,"conserved finite native powder");
 test(f.secondRelease&&peakTrigger>=40&&lateMov>100,"actual upstream motion opens lower cornice with downstream flow");
 test(v.surfTicks>120&&throatContact>60&&runoutSurf>10&&savedThroat,"sustained moving support in headwall throat and runout");
 test(f.hops>0&&f.landings>0,"hop and recovery");
 test(v.save(dir/L"05-needle-end.bmp"),"finish capture");
 v.key('R',true);test(v.ride->frame().snowCount==init.snowCount&&!v.ride->frame().secondRelease,"authored reset");
 v.key('K',true);test(v.ride->profile()==Profile::Skimmer&&v.ride->frame().sampledTotal+24==init.sampledTotal,"same terrain with distinct Skimmer shape");
 v.key(VK_SPACE,true);for(unsigned i=0;i<420&&v.ride->frame().result==Result::Riding;++i){auto a=v.ride->frame();const float target=.50f;float proj=a.board.z+.45f*a.lateral;v.left=proj>target+.10f;v.right=proj<target-.10f;v.flat=!(v.left||v.right);v.straighten=v.flat;v.step();}
 auto fast=v.ride->frame();std::printf("NEEDLE skimmer result=%d ticks=%u x=%.3f z=%.3f surf=%u hard=%u\n",int(fast.result),fast.ticks,fast.board.x,fast.board.z,v.surfTicks,fast.hardLandings);test(v.save(dir/L"06-needle-skimmer.bmp"),"distinct board capture");
 test(fast.result==Result::Finished&&fast.ticks<f.ticks&&v.surfTicks<30,"fast escape completes with little or no true surf");
 v.key('4',true);test(v.ride->course()==Course::WhiteoutXL&&v.ride->frame().snowCount==15620,"previous course remains selectable");
 std::printf("NEEDLE witness %u checks, %u failed\n",n,bad);return bad?1:0;
}

int xlWitness(std::filesystem::path dir){
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::WhiteoutXL,Profile::FlowCarve);
 unsigned n=0,bad=0;auto test=[&](bool ok,const char* what){++n;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",what);}};
 auto initial=v.ride->frame();test(initial.snowCount==15620&&initial.triggerStock==0&&initial.thirdRelease==0,"actual three authored powder reservoirs");
 test(v.save(dir/L"01-xl-ready.bmp"),"start capture");
 v.key(VK_SPACE,true);
 unsigned peak=0,triggerPeak=0,firstThird=0,lateMoving=0,lateSurf=0;float maxGpu=0,maxSpeed=0;double sumStep=0,sumSample=0;unsigned nonfinite=0;
 for(unsigned i=0;i<540&&v.ride->frame().result==Result::Riding;++i){
  auto g=v.ride->frame();
  v.brake=g.board.x>.75f&&i<220;
  const float target=g.board.x<3.85f?.34f:-.55f;const float projected=g.board.z+.50f*g.lateral;v.left=projected>target+.10f;v.right=projected<target-.10f;v.flat=!(v.left||v.right);v.straighten=v.flat;
  v.step();g=v.ride->frame();
  peak=std::max(peak,g.movingPowder);triggerPeak=std::max(triggerPeak,g.triggerStock);maxGpu=std::max(maxGpu,g.solverGpuMs);maxSpeed=std::max(maxSpeed,g.planarSpeed);sumStep+=g.stepCallMs;sumSample+=g.sampleMs;
  if(g.thirdRelease){if(!firstThird){firstThird=g.ticks;test(v.save(dir/L"02-third-release.bmp"),"third gate release capture");}
   unsigned late=0;for(auto& p:v.ride->particles())late+=p.material==0&&p.position.x>7.55f&&p.position.z>.4f&&p.velocity.x>.5f;
   lateMoving=std::max(lateMoving,late);}
  if(g.board.x>4.f&&v.surfing())++lateSurf;
  if(i%30==0)std::printf("tick=%u x=%.2f z=%.2f speed=%.2f moving=%u trigger=%u released=%u gpu=%.3f\n",g.ticks,g.board.x,g.board.z,g.planarSpeed,g.movingPowder,g.triggerStock,g.thirdRelease,g.solverGpuMs);
 }
 auto g=v.ride->frame();for(auto& p:v.ride->particles())nonfinite+=!std::isfinite(p.position.x)||!std::isfinite(p.position.y)||!std::isfinite(p.position.z);
 std::printf("XL result=%d ticks=%u x=%.3f z=%.3f total=%u stock=%u peakMoving=%u triggerPeak=%u second=%u third=%u lateMoving=%u maxGPU=%.3f averageStep=%.3f averageSample=%.3f maxSpeed=%.3f surf=%u lateSurf=%u nonfinite=%u\n",int(g.result),g.ticks,g.board.x,g.board.z,g.sampledTotal,g.snowCount,peak,triggerPeak,g.secondRelease,g.thirdRelease,lateMoving,maxGpu,sumStep/std::max(1u,g.ticks),sumSample/std::max(1u,g.ticks),maxSpeed,v.surfTicks,lateSurf,nonfinite);
 test(g.result==Result::Finished,"controlled XL finish");test(g.snowCount==initial.snowCount&&!nonfinite,"finite conserved powder");test(peak>7185,"more moving grains than entire baseline powder stock");test(g.secondRelease&&g.thirdRelease>g.secondRelease&&triggerPeak>=40,"upstream measured flow opens third gate after second");test(lateMoving>100,"native downstream moving high-side grain front");test(v.surfTicks>10&&lateSurf>5,"moving surf including lower chute");
 test(v.save(dir/L"03-xl-end.bmp"),"final capture");v.key('R',true);test(v.ride->frame().thirdRelease==0&&v.ride->frame().triggerStock==0&&v.ride->frame().snowCount==initial.snowCount,"reset clears physical trigger and stock");
 v.key('3',true);test(v.ride->frame().snowCount==7185,"original Whiteout retained");
 std::printf("XL witness %u tests, %u failed\n",n,bad);return bad?1:0;
}
int whiteoutWitness(std::filesystem::path dir){
 std::filesystem::create_directories(dir);View v;v.ride=std::make_unique<screefall::Ride>();
 unsigned n=0,bad=0;auto test=[&](bool ok,const char* what){++n;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",what);}};
 v.key('3',true);auto start=v.ride->frame();test(v.ride->course()==Course::Whiteout&&start.snowCount==7185,"actual whiteout start");
 test(v.save(dir/L"01-whiteout-ready.bmp"),"start frame");
 v.key(VK_SPACE,true);v.key('S',true);for(int i=0;i<90;++i)v.step();
 test(!v.ride->frame().secondRelease,"braked board leaves secondary gate closed");
 v.key('R',true);v.key(VK_SPACE,true);
 float maxFlow=0,maxSupport=0,maxSpeed=0;unsigned localLate=0,movingLate=0;float furthest=-10;
 for(int i=0;i<850&&v.ride->frame().result==Result::Riding;++i){
  auto f=v.ride->frame();
  if(f.board.x>3.9f&&f.board.z>-.62f)v.left=true;else v.left=false;
  v.brake=f.board.x>4.4f&&f.board.x<5.8f&&i<205;
  if(f.board.x>3.9f&&!f.hops)v.hop=true;
  v.step();f=v.ride->frame();maxFlow=std::max(maxFlow,f.flow);maxSupport=std::max(maxSupport,f.support);maxSpeed=std::max(maxSpeed,f.speed);
  if(f.board.x>4.4f){localLate+=f.localSnow>6;unsigned m=0;for(auto& p:v.ride->particles())if(p.material==0&&p.position.x>4.4f&&p.velocity.x>.5f){++m;furthest=std::max(furthest,p.position.x);}movingLate=std::max(movingLate,m);}
  if(i==110)test(v.save(dir/L"02-release.bmp"),"release frame");
  if(i==180){v.camera=Camera::Rider;test(v.save(dir/L"03-descent.bmp"),"rider frame");}
 }
 auto f=v.ride->frame();v.camera=Camera::Overview;test(v.save(dir/L"04-finish.bmp"),"end frame");
 unsigned nonfinite=0;for(auto& p:v.ride->particles())nonfinite+=!std::isfinite(p.position.x)||!std::isfinite(p.position.y)||!std::isfinite(p.position.z);
 std::printf("whiteout result=%d ticks=%u x=%.3f z=%.3f speed=%.3f peakflow=%.3f support=%.3f lateLocalTicks=%u movingLate=%u frontier=%.3f releaseTick=%u hops=%u landings=%u count=%u nonfinite=%u\n",int(f.result),f.ticks,f.board.x,f.board.z,maxSpeed,maxFlow,maxSupport,localLate,movingLate,furthest,f.secondRelease,f.hops,f.landings,f.snowCount,nonfinite);
 test(f.result==Result::Finished&&maxSpeed>3.5f,"high-speed finish");test(f.secondRelease&&movingLate>100&&furthest>5.5f,"genuine secondary moving front");test(f.hops==1&&f.landings==1,"one recovery landing");
 test(f.snowCount==start.snowCount&&!nonfinite,"finite retained powder");
 const auto fastSurf=v.surfTicks,fastContact=v.powderTicks;
 v.key('R',true);test(v.ride->frame().ticks==0&&!v.ride->frame().secondRelease&&v.ride->frame().snowCount==start.snowCount&&!v.surfTicks&&!v.powderTicks,"reset closes both releases and clears surf clock");
 v.key(VK_SPACE,true);
 unsigned waitAt=0,flowTicks=0;float localPeak=0,lateFlow=0,lateSupport=0;bool capturedSurf=false;
 for(int i=0;i<850&&v.ride->frame().result==Result::Riding;++i){
  auto g=v.ride->frame();
  if(g.board.x>.75f&&!waitAt)waitAt=g.ticks;
  v.brake=waitAt&&g.ticks<waitAt+175;
  v.left=g.board.x>3.85f&&g.board.z>-.60f;
  v.step();g=v.ride->frame();
  if(g.board.x>4.4f&&g.board.x<8.8f){flowTicks+=g.localSnow>8&&g.flow>.5f;localPeak=std::max(localPeak,g.localSnow);lateFlow=std::max(lateFlow,g.flow);lateSupport=std::max(lateSupport,g.support);}
  if(i%20==0&&g.board.x>2.f)std::printf("trace t=%d x=%.2f z=%.2f v=%.2f snow=%.0f flow=%.2f support=%.2f\n",i,g.board.x,g.board.z,g.speed,g.localSnow,g.flow,g.support);
  if(!capturedSurf&&g.board.x>4.4f&&g.board.x<8.8f&&v.surfing()){v.camera=Camera::Rider;capturedSurf=true;test(v.save(dir/L"05-powder-line.bmp"),"actual moving board and powder frame");}
 }
 auto g=v.ride->frame();
 std::printf("powder line result=%d ticks=%u x=%.3f z=%.3f localPeak=%.0f lateFlow=%.3f support=%.3f movingContactTicks=%u\n",int(g.result),g.ticks,g.board.x,g.board.z,localPeak,lateFlow,lateSupport,flowTicks);
 test(g.result==Result::Finished&&flowTicks>10&&lateSupport>.03f,"alternate controlled moving powder line");
 std::printf("actual surf ticks fast=%u/%u contact versus intercept=%u/%u contact\n",fastSurf,fastContact,v.surfTicks,v.powderTicks);
 test(capturedSurf&&v.surfTicks>fastSurf&&v.powderTicks>=v.surfTicks,"intercept has longer honest surf clock");
 v.camera=Camera::Overview;test(v.save(dir/L"06-intercept-finish.bmp"),"intercept finish with surf clock");
 v.key('2',true);test(v.ride->course()==Course::RidgeChute,"original Ridge selectable");v.key('1',true);test(v.ride->course()==Course::SlateBowl,"original Slate selectable");
 std::printf("%u checks, %u failed\n",n,bad);return bad?1:0;
}
int ridgeWitness(std::filesystem::path dir){
 std::filesystem::create_directories(dir);View v;v.ride=std::make_unique<screefall::Ride>();
 unsigned checks=0,fail=0;auto test=[&](bool ok,const char* n){++checks;if(!ok){++fail;std::fprintf(stderr,"FAIL %s\n",n);}};
 v.key('2',true);test(v.ride->course()==Course::RidgeChute&&v.ride->frame().ticks==0,"Ridge selected");
 const auto start=v.ride->frame();test(v.save(dir/L"01-ridge-ready.bmp"),"ready");
 struct Stats{float support=0,flow=0,meanSnow=0;unsigned chute=0,shelf=0; screefall::Frame f;};
 auto run=[&](int direction,bool capture){Stats s;v.key(VK_SPACE,true);v.key(VK_SPACE,false);v.key(direction<0?'A':'D',true);
  for(int i=0;i<1000&&v.ride->frame().result==Result::Riding;++i){
   if(i==(direction<0?32:48))v.key(direction<0?'A':'D',false);
   if(i==65){v.key(VK_SPACE,true);v.key(VK_SPACE,false);}
   v.step();auto f=v.ride->frame();s.support=std::max(s.support,f.support);s.flow=std::max(s.flow,f.flow);s.meanSnow+=f.localSnow;s.chute+=f.board.z<-.3f;s.shelf+=f.board.z>.48f;
   if(i==95&&capture){v.camera=Camera::Rider;test(v.save(dir/(direction<0?L"02-chute.bmp":L"04-shelf.bmp")),"ride frame");}
  }
  s.f=v.ride->frame();s.meanSnow/=std::max(1u,s.f.ticks);
  std::printf("ridge direction %d result=%d ticks=%u x=%.3f z=%.3f support=%.3f flow=%.3f meanSnow=%.2f chute=%u shelf=%u snow=%u/%u hops=%u lands=%u\n",direction,int(s.f.result),s.f.ticks,s.f.board.x,s.f.board.z,s.support,s.flow,s.meanSnow,s.chute,s.shelf,s.f.snowPast,s.f.snowCount,s.f.hops,s.f.landings);
  if(capture){v.camera=Camera::Overview;test(v.save(dir/(direction<0?L"03-chute-finish.bmp":L"05-shelf-finish.bmp")),"finish frame");}
  unsigned bad=0;for(const auto& p:v.ride->particles())bad+=!std::isfinite(p.position.x)||!std::isfinite(p.position.y)||!std::isfinite(p.position.z);
  test(bad==0&&s.f.snowCount==start.snowCount,"native finite powder count");
  return s;
 };
 auto a=run(-1,true);test(a.f.result==Result::Finished&&a.chute>50&&a.f.landings==1,"powder route finished");v.key('R',true);test(v.ride->frame().ticks==0&&v.ride->frame().snowCount==start.snowCount&&v.ride->frame().board.x==start.board.x&&std::abs(v.ride->frame().snowTravel)<.001f,"reset exact");
 auto b=run(1,true);test(b.f.result==Result::Finished&&b.shelf>50&&b.f.landings==1,"firm shelf finished");test(a.meanSnow>b.meanSnow+2.f,"different live grain exposure");
 v.key('R',true);v.key(VK_SPACE,true);v.key('D',true);for(int i=0;i<400&&v.ride->frame().result==Result::Riding;++i)v.step();test(v.ride->frame().result==Result::Wipeout,"held edge wipes out");test(v.save(dir/L"06-wipeout.bmp"),"wipeout capture");
 v.key('1',true);test(v.ride->course()==Course::SlateBowl&&v.ride->frame().snowCount==2544,"Slate restored");v.key('2',true);test(v.ride->course()==Course::RidgeChute&&v.ride->frame().snowCount==start.snowCount,"Ridge restored");
 std::printf("%u checks %u failed\n",checks,fail);return fail?1:0;
}
int passportFileWitness(std::filesystem::path dir){
 const auto work=dir/(L"migration-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(std::chrono::steady_clock::now().time_since_epoch().count()));
 std::filesystem::create_directories(work);
 unsigned n=0,bad=0;auto test=[&](bool ok,const char* msg){++n;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",msg);}};
 auto bytes=[](const std::filesystem::path& p){std::ifstream in(p,std::ios::binary);return std::string(std::istreambuf_iterator<char>(in),{});};
 const auto path=work/L"personal.records";
 View::Ledger old{};
 std::ostringstream v1;v1<<"SCREEFALL-PB 1\n";
 for(unsigned c=0;c<screefall::oldPassportCourses;++c)for(unsigned p=0;p<screefall::passportProfiles;++p){
  auto& r=old[c][p];r={1,180+c*5+p,25,20,2};
  v1<<c<<' '<<p<<' '<<r.finishes<<' '<<r.fastest<<' '<<r.bestSurf<<' '<<r.bestStreak<<' '<<r.medal<<'\n';
 }
 {std::ofstream out(path,std::ios::binary);out<<v1.str();}
 View loaded;
 test(loaded.loadLedger(path)&&loaded.challenge==old,"ordinary View opens all seven v1 rows plus blank Grand row");
 test(bytes(path)==v1.str(),"load never rewrites original v1 file");
 auto expected=old;
 expected[7][1]={1,420,287,90,3};
 test(screefall::recordPassportFinish(loaded.challenge[7][1],420,287,90)&&loaded.challenge==expected,"actual production record helper changes Grand/FlowCarve only");
 test(loaded.saveLedger()&&bytes(path).starts_with("SCREEFALL-PB 2"),"ordinary View saves v2 through atomic replacement");
 View reopened;test(reopened.loadLedger(path)&&reopened.challenge==expected,"ordinary reopen preserves all forty exact identities");
 auto invalid=work/L"unknown.records";{std::ofstream out(invalid,std::ios::binary);out<<"SCREEFALL-PB 99\n";}
 View refused;refused.challenge=expected;
 test(!refused.loadLedger(invalid)&&refused.ledgerBlocked&&!refused.saveLedger()&&bytes(invalid)=="SCREEFALL-PB 99\n"&&refused.challenge==expected,"unknown file remains untouched");
 auto truncated=work/L"truncated.records";{std::ofstream out(truncated,std::ios::binary);out<<v1.str().substr(0,v1.str().size()-5);}
 const auto prior=bytes(truncated);View cut;cut.challenge=expected;
 test(!cut.loadLedger(truncated)&&!cut.saveLedger()&&cut.challenge==expected&&bytes(truncated)==prior,"partial v1 rejected atomically");
 const auto blocked=work/L"existing-directory";std::filesystem::create_directory(blocked);View failure;failure.challenge=expected;failure.ledgerPath=blocked;
 test(!failure.saveLedger()&&failure.challenge==expected&&std::filesystem::is_directory(blocked),"failed replacement preserves existing target");
 std::printf("passport native file %u checks, %u failed (no Ride or GPU)\n",n,bad);return bad?1:0;
}
int challengeWitness(std::filesystem::path dir){
 std::filesystem::create_directories(dir);View v;v.ride=std::make_unique<screefall::Ride>();
 unsigned n=0,bad=0;auto t=[&](bool ok,const char* msg){++n;if(!ok){++bad;std::fprintf(stderr,"FAIL %s\n",msg);}};
 const auto ledgerDir=dir/(L"ledger-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(std::chrono::steady_clock::now().time_since_epoch().count()));
 std::filesystem::create_directories(ledgerDir);const auto ledger=ledgerDir/L"test-personal.records";
 t(!std::filesystem::exists(ledger)&&v.loadLedger(ledger),"new isolated ledger begins blank");
 v.key('2',true);t(v.canonical()&&!v.record().finishes,"canonical Ridge begins unranked");
 for(unsigned i=0;i<30;++i)v.step();t(!v.record().finishes,"ready ticks do not award");
 auto run=[&](int direction){
  v.key(VK_SPACE,true);v.key(VK_SPACE,false);v.key(direction<0?'A':'D',true);
  for(int i=0;i<1000&&v.ride->frame().result==Result::Riding;++i){
   if(i==(direction<0?32:48))v.key(direction<0?'A':'D',false);
   if(i==65){v.key(VK_SPACE,true);v.key(VK_SPACE,false);}
   v.step();
  }
  std::printf("run %d result=%d ticks=%u surf=%u chain=%u medal=%u\n",direction,int(v.ride->frame().result),v.ride->frame().ticks,v.surfTicks,v.longest,v.earned);
  t(v.ride->frame().result==Result::Finished&&v.ride->frame().landings==1,"native controlled ride finished with landing");
  t(v.longest<=v.surfTicks&&v.surfTicks<=v.powderTicks,"moving powder chain bounded by native contact");
 };
 run(-1);const auto a=v.record();t(a.finishes==1&&a.fastest==v.ride->frame().ticks&&a.bestSurf==v.surfTicks&&a.bestStreak==v.longest&&a.medal==v.earned,"finished native run commits exact observations");
 t(a.medal==2&&a.bestSurf>=20&&a.bestStreak>0,"actual powder line earns silver");
 for(int i=0;i<20;++i)v.step();t(v.record().finishes==1,"terminal ticks cannot award twice");
 t(v.save(dir/L"01-powder-finish.bmp"),"actual end HUD capture");
 v.key('R',true);t(!v.surfTicks&&!v.longest&&!v.earned&&v.record().finishes==1,"reset clears attempt but retains PB");
 run(1);const auto b=v.record();t(b.finishes==2&&b.fastest==std::min(a.fastest,v.ride->frame().ticks)&&b.bestSurf==std::max(a.bestSurf,v.surfTicks)&&b.bestStreak==std::max(a.bestStreak,v.longest),"separate records keep maxima and time minimum");
 t(v.earned==1&&b.medal==2&&b.bestSurf>v.surfTicks,"firm escape earns bronze without erasing silver");
 v.key('R',true);v.key(VK_SPACE,true);v.key('D',true);for(int i=0;i<400&&v.ride->frame().result==Result::Riding;++i)v.step();
 t(v.ride->frame().result==Result::Wipeout&&v.record().finishes==2&&!v.earned,"wipeout never awards");
 v.key('R',true);v.key(VK_SPACE,true);for(int i=0;i<10;++i)v.step();v.key('P',true);auto ticks=v.ride->frame().ticks;auto surf=v.surfTicks;for(int i=0;i<30;++i)v.step();
 t(v.ride->frame().ticks==ticks&&v.surfTicks==surf,"pause does not farm time or surf");
 v.key('R',true);t(v.record().finishes==2,"abandoned attempt cannot award");
 View ridgeDisk;t(ridgeDisk.loadLedger(ledger)&&ridgeDisk.challenge==v.challenge,"wipeout, pause and abandoned run leave persisted Ridge records unchanged");
 v.key('M',true);t(!v.record().finishes,"rig records isolated");v.key('M',true);t(v.record().finishes==2,"switch-back retains PB");
 v.key('1',true);t(!v.record().finishes,"course records isolated");v.key('2',true);t(v.record().finishes==2,"course switch-back retains PB");
 v.key('7',true);t(v.canonical(),"stock Crown eligible");v.key('U',true);t(!v.canonical(),"modified stock unranked");
 v.key('7',true);v.key('L',true);t(!v.canonical(),"alternate launch unranked");v.key('7',true);v.key(VK_F8,true);t(!v.canonical(),"authored course unranked");
 v.key('5',true);v.key('M',true);v.key(VK_SPACE,true);
 for(unsigned i=0;i<850&&v.ride->frame().result==Result::Riding;++i){
  auto f=v.ride->frame();const float target=f.board.x<2.3f?-.02f:f.board.x<4.45f?.12f:f.board.x<7.5f?-.62f:-.32f;
  const float projected=f.board.z+.45f*f.lateral;
  v.left=projected>target+.10f;v.right=projected<target-.10f;v.flat=!(v.left||v.right);v.straighten=v.flat;
  v.brake=(f.board.x<.3f&&i<130)||(f.board.x>4.6f&&f.board.x<6.25f&&i<330);
  if(f.board.x>8.1f&&!f.hops)v.hop=true;v.step();
 }
 std::printf("Needle result=%d ticks=%u surf=%u chain=%u medal=%u\n",int(v.ride->frame().result),v.ride->frame().ticks,v.surfTicks,v.longest,v.earned);
 t(v.ride->frame().result==Result::Finished&&v.ride->frame().secondRelease&&v.record().medal==3&&v.surfTicks>=90&&v.longest>=45,"native Needle ride opens cornice and earns gold");
 t(v.save(dir/L"02-needle-gold.bmp"),"gold HUD capture");
 const auto expected=v.challenge;View reopened;
 t(reopened.loadLedger(ledger)&&reopened.challenge==expected,"actual ranked finishes saved and new view reopens exact ledger");
 t(reopened.challenge[1]!=reopened.challenge[4],"different course rows retained");
 v.key('B',true);t(v.ledgerOpen&&v.save(dir/L"03-passport.bmp"),"shared B action opens rendered passport after finish");
 v.key('B',true);t(!v.ledgerOpen,"B closes passport without resetting results");
 auto invalid=ledgerDir/L"invalid.records";{std::ofstream out(invalid);out<<"SCREEFALL-PB 99\n";}
 View refused;refused.challenge=expected;
 t(!refused.loadLedger(invalid)&&refused.ledgerBlocked&&refused.challenge==expected&&!refused.saveLedger(),"unknown version rejected without mutating existing records or overwriting file");
 std::ifstream check(invalid);std::string unchanged((std::istreambuf_iterator<char>(check)),{});
 t(unchanged=="SCREEFALL-PB 99\n","unknown file preserved byte for byte");
 for(const auto& badText:{"SCREEFALL-PB 1 -1 0 0 0 0 0 0","SCREEFALL-PB 1 0 0 1 0 10 100 3","SCREEFALL-PB 1 0 0 4294967296 1 0 0 1"}){
  std::istringstream in(badText);auto original=expected;
  t(!View::readLedger(in,original)&&original==expected,"malformed/overflow/contradictory record rejected atomically");
 }
 auto blocked=ledgerDir/L"cannot-replace-directory";std::filesystem::create_directory(blocked);
 View noWrite;noWrite.ledgerPath=blocked;noWrite.challenge=expected;
 t(!noWrite.saveLedger()&&noWrite.challenge==expected&&std::filesystem::is_directory(blocked),"failed save preserves memory and existing destination");
 v.key('R',true);v.key(VK_SPACE,true);v.key('B',true);
 t(!v.ledgerOpen&&v.ride->frame().result==Result::Riding,"passport cannot interrupt live ride");
 View afterAbandon;t(afterAbandon.loadLedger(ledger)&&afterAbandon.challenge==expected,"unfinished next run cannot alter persisted records");
 t(View::medalFor(0,0)==1&&View::medalFor(19,19)==1&&View::medalFor(20,1)==2&&View::medalFor(90,44)==2&&View::medalFor(90,45)==3,"medal boundaries require both total and continuous surf");
 std::printf("challenge witness %u checks %u failures\n",n,bad);return bad?1:0;
}
int witness(std::filesystem::path dir){
 std::filesystem::create_directories(dir);
 View v;v.ride=std::make_unique<screefall::Ride>();
 unsigned tests=0,fail=0;
 auto test=[&](bool pass,const char* name){++tests;if(!pass){++fail;std::fprintf(stderr,"FAIL %s\n",name);}};
 test(v.save(dir/L"01-ready.bmp"),"ready frame");
 auto trace=[&](View& a,bool capture){
  a.key(VK_SPACE,true);a.key(VK_SPACE,false);
  a.key('A',true);
  float maxSupport=0,maxFlow=0,peakY=0;
  for(int i=0;i<720&&a.ride->frame().result==Result::Riding;++i){
   if(i==25)a.key('A',false);
   if(i==43){a.key(VK_SPACE,true);a.key(VK_SPACE,false);}
   if(i==55&&capture){a.key('C',true);test(a.save(dir/L"02-hop-rider.bmp"),"hop frame");}
   if(i==120&&capture){a.key('C',true);test(a.save(dir/L"03-plan.bmp"),"plan frame");}
   a.step();auto f=a.ride->frame();
   maxSupport=std::max(maxSupport,f.support);maxFlow=std::max(maxFlow,f.flow);
   peakY=std::max(peakY,f.board.y-screefall::terrain(f.board.x,f.board.z));
  }
  auto f=a.ride->frame();
  std::printf("ride result=%d ticks=%u x=%.3f z=%.3f speed=%.3f snow=%u/%u h=%.3f maxFlow=%.3f maxSupport=%.3f hops=%u landings=%u\n",int(f.result),f.ticks,f.board.x,f.board.z,f.speed,f.snowPast,f.snowCount,peakY,maxFlow,maxSupport,f.hops,f.landings);
  if(capture){
   test(maxSupport>.08f&&maxFlow>.4f,"actual sampled powder support and flow");
   test(peakY>.40f,"airborne board clearance");
   unsigned escaped=0,bad=0;
   for(const auto& p:a.ride->particles()){
    bad+=!(std::isfinite(p.position.x)&&std::isfinite(p.position.y)&&std::isfinite(p.position.z));
    if(p.material==0)escaped+=p.position.x<-2.97f||p.position.y<screefall::terrain(p.position.x,p.position.z)-.16f;
   }
   std::printf("finish powder escaped uphill or beneath slope=%u; nonfinite=%u; particles=%zu\n",escaped,bad,a.ride->particles().size());
   test(bad==0&&f.snowCount==2544,"finite particles, retained powder identity count");
   test(escaped<26,"at least 99 percent powder stays above mountain/in uphill bound");
  }
  return f;
 };
 auto live=trace(v,true);test(live.result==Result::Finished,"finish");test(live.hops==1&&live.landings==1,"hop and real landing");
 v.camera=Camera::Overview;test(v.save(dir/L"04-finish.bmp"),"finish frame");
 v.key('R',true);test(v.ride->frame().ticks==0&&v.ride->frame().hops==0&&v.camera==Camera::Overview,"reset");
 v.key(VK_SPACE,true);v.key('D',true);for(int i=0;i<6;i++)v.step();v.focusLost();auto before=v.ride->frame().ticks;for(int i=0;i<20;i++)v.step();test(v.ride->frame().ticks==before&&!v.right&&!v.hop,"focus pause");
 v.key('P',true);test(!v.paused&&!v.right,"resume clean");
 v.key('D',true);for(int i=0;i<180&&v.ride->frame().result==Result::Riding;i++)v.step();test(v.ride->frame().result==Result::Wipeout,"wipeout");test(v.save(dir/L"05-wipeout.bmp"),"wipeout frame");
 View bare;bare.ride=std::make_unique<screefall::Ride>(true,false);auto baseline=trace(bare,false);
 test(std::abs(int(live.ticks)-int(baseline.ticks))>2||std::abs(live.board.z-baseline.board.z)>.03f||std::abs(live.speed-baseline.speed)>.05f,"sampled feedback changed outcome");
 std::printf("%u checks, %u failures\n",tests,fail);return fail?1:0;
}
LRESULT CALLBACK handle(HWND wnd,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_NCCREATE)SetWindowLongPtrW(wnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
 auto* v=reinterpret_cast<View*>(GetWindowLongPtrW(wnd,GWLP_USERDATA));if(!v)return DefWindowProcW(wnd,msg,wp,lp);
 try{
 switch(msg){
 case WM_PAINT:v->paint(wnd);return 0;
 case WM_ERASEBKGND:return 1;
 case WM_TIMER:{
  auto now=std::chrono::steady_clock::now();v->carry+=std::min(.075,std::chrono::duration<double>(now-v->last).count());v->last=now;
  for(int i=0;i<3&&v->carry>=1./60;i++,v->carry-=1./60)v->step();
  v->carry=std::min(v->carry,.025);InvalidateRect(wnd,nullptr,FALSE);return 0;}
 case WM_KEYDOWN:if(wp==VK_ESCAPE){DestroyWindow(wnd);return 0;}v->key(wp,true,(lp&(1LL<<30))!=0);return 0;
 case WM_KEYUP:v->key(wp,false);return 0;
 case WM_KILLFOCUS:v->focusLost();return 0;
 case WM_DESTROY:KillTimer(wnd,1);PostQuitMessage(0);return 0;
 }
 }catch(const std::exception& e){MessageBoxA(wnd,e.what(),"SCREEFALL runtime error",MB_OK|MB_ICONERROR);DestroyWindow(wnd);return 0;}
 return DefWindowProcW(wnd,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR command,int show)try{
 std::wstring args=command;const bool passport=args.rfind(L"--passport-file-witness ",0)==0;const bool stamp=args.rfind(L"--stamp-witness ",0)==0;const bool footprint=args.rfind(L"--footprint-witness ",0)==0;const bool renderCull=args.rfind(L"--render-cull-witness ",0)==0;const bool escape=args.rfind(L"--grand-escape-witness ",0)==0;const bool recovery=args.rfind(L"--recovery-witness ",0)==0;const bool grand=args.rfind(L"--grand-witness ",0)==0;const bool challenge=args.rfind(L"--challenge-witness ",0)==0;const bool workshopHistory=args.rfind(L"--workshop-history-witness ",0)==0;const bool runnel=args.rfind(L"--runnel-witness ",0)==0;const bool finish=args.rfind(L"--finish-witness ",0)==0;const bool splitSill=args.rfind(L"--split-sill-witness ",0)==0;const bool reservoir=args.rfind(L"--reservoir-witness ",0)==0;const bool author=args.rfind(L"--author-witness ",0)==0;const bool stock=args.rfind(L"--stock-witness ",0)==0;const bool crown=args.rfind(L"--crown-witness ",0)==0;const bool rift=args.rfind(L"--rift-witness ",0)==0;const bool runners=args.rfind(L"--runners-witness ",0)==0;const bool needle=args.rfind(L"--needle-witness ",0)==0;const bool powder=args.rfind(L"--skimmer-powder-witness ",0)==0;const bool skim=args.rfind(L"--skimmer-witness ",0)==0;const bool xl=args.rfind(L"--xl-witness ",0)==0;const bool carve=args.rfind(L"--carve-witness ",0)==0;const bool whiteout=args.rfind(L"--whiteout-witness ",0)==0;const bool ridge=args.rfind(L"--ridge-witness ",0)==0;const std::wstring prefix=passport?L"--passport-file-witness ":stamp?L"--stamp-witness ":footprint?L"--footprint-witness ":renderCull?L"--render-cull-witness ":escape?L"--grand-escape-witness ":recovery?L"--recovery-witness ":grand?L"--grand-witness ":challenge?L"--challenge-witness ":workshopHistory?L"--workshop-history-witness ":runnel?L"--runnel-witness ":finish?L"--finish-witness ":splitSill?L"--split-sill-witness ":reservoir?L"--reservoir-witness ":author?L"--author-witness ":stock?L"--stock-witness ":crown?L"--crown-witness ":rift?L"--rift-witness ":runners?L"--runners-witness ":needle?L"--needle-witness ":powder?L"--skimmer-powder-witness ":skim?L"--skimmer-witness ":xl?L"--xl-witness ":carve?L"--carve-witness ":whiteout?L"--whiteout-witness ":ridge?L"--ridge-witness ":L"--witness ";
 if(args.rfind(prefix,0)==0){setFatalQuiet(true);auto path=args.substr(prefix.size());if(path.size()>1&&path.front()==L'"'&&path.back()==L'"')path=path.substr(1,path.size()-2);
  std::filesystem::create_directories(path);FILE* log=nullptr;_wfreopen_s(&log,(std::filesystem::path(path)/L"witness.log").c_str(),L"w",stdout);FILE* err=nullptr;_wfreopen_s(&err,(std::filesystem::path(path)/L"errors.log").c_str(),L"w",stderr);
  return passport?passportFileWitness(path):stamp?stampWitness(path):footprint?footprintWitness(path):renderCull?renderCullWitness(path):escape?grandEscapeWitness(path):recovery?recoveryWitness(path):grand?grandWitness(path):challenge?challengeWitness(path):workshopHistory?workshopHistoryWitness(path):runnel?runnelWitness(path):finish?finishWitness(path):splitSill?splitSillWitness(path):reservoir?reservoirWitness(path):author?authorWitness(path):stock?stockWitness(path):crown?crownWitness(path):rift?riftWitness(path):runners?runnersWitness(path):needle?needleWitness(path):powder?skimmerPowderWitness(path):skim?skimmerWitness(path):xl?xlWitness(path):carve?carveWitness(path):whiteout?whiteoutWitness(path):ridge?ridgeWitness(path):witness(path);}
 View v;v.ride=std::make_unique<screefall::Ride>(true,true,Course::SlateBowl,Profile::FlowCarve);v.loadLedger(L"screefall-personal.records");
 WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=handle;wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));wc.lpszClassName=L"ScreefallBowl";
 if(!RegisterClassW(&wc))return 1;
 auto wnd=CreateWindowExW(0,wc.lpszClassName,L"SCREEFALL - Avalanche Surfing",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1120,760,nullptr,nullptr,inst,&v);
 if(!wnd)return 2;ShowWindow(wnd,show);SetTimer(wnd,1,12,nullptr);
 MSG m{};while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}return int(m.wParam);
}catch(const std::exception& e){if(!std::wstring(command).starts_with(L"--passport-file-witness ")&&!std::wstring(command).starts_with(L"--stamp-witness ")&&!std::wstring(command).starts_with(L"--footprint-witness ")&&!std::wstring(command).starts_with(L"--render-cull-witness ")&&!std::wstring(command).starts_with(L"--grand-escape-witness ")&&!std::wstring(command).starts_with(L"--recovery-witness ")&&!std::wstring(command).starts_with(L"--grand-witness ")&&!std::wstring(command).starts_with(L"--challenge-witness ")&&!std::wstring(command).starts_with(L"--runnel-witness ")&&!std::wstring(command).starts_with(L"--finish-witness ")&&!std::wstring(command).starts_with(L"--split-sill-witness ")&&!std::wstring(command).starts_with(L"--reservoir-witness ")&&!std::wstring(command).starts_with(L"--author-witness ")&&!std::wstring(command).starts_with(L"--stock-witness ")&&!std::wstring(command).starts_with(L"--crown-witness ")&&!std::wstring(command).starts_with(L"--rift-witness ")&&!std::wstring(command).starts_with(L"--runners-witness ")&&!std::wstring(command).starts_with(L"--needle-witness ")&&!std::wstring(command).starts_with(L"--witness ")&&!std::wstring(command).starts_with(L"--whiteout-witness ")&&!std::wstring(command).starts_with(L"--ridge-witness ")&&!std::wstring(command).starts_with(L"--carve-witness ")&&!std::wstring(command).starts_with(L"--xl-witness ")&&!std::wstring(command).starts_with(L"--skimmer-witness ")&&!std::wstring(command).starts_with(L"--skimmer-powder-witness "))MessageBoxA(nullptr,e.what(),"SCREEFALL startup error",MB_OK|MB_ICONERROR);return 3;}
