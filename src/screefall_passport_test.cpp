#include "screefall_passport.h"
#include <cstdio>
#include <sstream>
using namespace screefall;
int main() {
    unsigned checks=0,failed=0;auto test=[&](bool b,const char* label){++checks;if(!b){++failed;std::fprintf(stderr,"FAIL %s\n",label);}};
    Passport prior{};
    for(unsigned c=0;c<oldPassportCourses;++c)for(unsigned p=0;p<passportProfiles;++p){
        auto& r=prior[c][p];recordPassportFinish(r,100+c*5+p,25,21);recordPassportFinish(r,90+c*5+p,0,0);
    }
    std::ostringstream v1;v1<<"SCREEFALL-PB 1\n";
    for(unsigned c=0;c<oldPassportCourses;++c)for(unsigned p=0;p<passportProfiles;++p){
        const auto& r=prior[c][p];v1<<c<<' '<<p<<' '<<r.finishes<<' '<<r.fastest<<' '<<r.bestSurf<<' '<<r.bestStreak<<' '<<r.medal<<'\n';
    }
    Passport migrated{};migrated[7][4]={1,10,0,0,1};
    std::istringstream in(v1.str());test(readPassport(in,migrated)&&migrated==prior,"exact v1 migration and zero Grand row");
    for(unsigned c=0;c<7;++c)for(unsigned p=0;p<5;++p)
        test(migrated[c][p]==prior[c][p],"original record identity preserved");
    test(canonicalPassport(7,false,false,13,13),"standard Grand eligible");
    test(!canonicalPassport(7,false,true,13,13)&&!canonicalPassport(7,true,false,13,13),"alternate/authored Grand excluded");
    test(!canonicalPassport(6,false,false,18,13)&&canonicalPassport(6,false,false,13,13)&&!canonicalPassport(8,false,false,13,13),"Crown/default identity and invalid course");
    auto& g=migrated[7][1];
    test(recordPassportFinish(g,420,287,90)&&g==PassportRecord{1,420,287,90,3},"Grand actual-shaped award metrics");
    test(recordPassportFinish(g,390,0,0)&&g==PassportRecord{2,390,287,90,3},"faster dry line retains surf award");
    for(unsigned c=0;c<7;++c)for(unsigned p=0;p<5;++p)test(migrated[c][p]==prior[c][p],"Grand independence");
    for(unsigned p:{0u,2u,3u,4u})test(migrated[7][p]==PassportRecord{},"rig isolation");
    std::ostringstream v2;test(writePassport(v2,migrated)&&v2.str().starts_with("SCREEFALL-PB 2\n"),"v2 writer");
    Passport reopened{};std::istringstream in2(v2.str());test(readPassport(in2,reopened)&&reopened==migrated,"v2 roundtrip");
    const std::string prefix="SCREEFALL-PB ";
    for(const auto& corrupt:{prefix+"99\n",v1.str()+"7 0 0 0 0 0 0\n",v2.str().substr(0,v2.str().size()-5),
       prefix+"2\n0 1 0 0 0 0 0\n",prefix+"1\n0 0 -1 1 0 0 1\n",prefix+"2\n0 0 1 0 1 2 3\n",
       prefix+"2\n0 0 4294967296 1 0 0 1\n"}){
        auto before=reopened;std::istringstream bad(corrupt);test(!readPassport(bad,reopened)&&reopened==before,"strict malformed/unknown rejection is atomic");
    }
    auto before=g;test(!recordPassportFinish(g,0,0,0)&&!recordPassportFinish(g,1,2,0)&&!recordPassportFinish(g,5,2,3)&&g==before,"invalid award cannot mutate record");
    Passport invalid=reopened;invalid[3][0]={1,0,1,1,1};std::ostringstream refused;
    test(!writePassport(refused,invalid)&&refused.str().empty(),"invalid output refused before serialization");
    g.finishes=std::numeric_limits<unsigned>::max();test(recordPassportFinish(g,400,20,10)&&g.finishes==std::numeric_limits<unsigned>::max(),"counter saturates");
    std::printf("passport host %u checks, %u failed\n",checks,failed);return failed?1:0;
}
