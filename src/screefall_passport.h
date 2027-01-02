#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <istream>
#include <limits>
#include <ostream>
#include <string>

namespace screefall {
inline constexpr unsigned oldPassportCourses=7,passportCourses=8,passportProfiles=5;
struct PassportRecord {
    unsigned finishes=0,fastest=0,bestSurf=0,bestStreak=0,medal=0;
    bool operator==(const PassportRecord&) const=default;
};
using Passport=std::array<std::array<PassportRecord,passportProfiles>,passportCourses>;

inline bool canonicalPassport(unsigned course,bool authored,bool alternate,unsigned west,unsigned east) {
    return course<passportCourses&&!authored&&!alternate&&(course!=6||(west==13&&east==13));
}
inline unsigned passportMedal(unsigned surf,unsigned chain) {
    return surf>=90&&chain>=45?3:surf>=20?2:1;
}
inline bool validPassportRecord(const PassportRecord& r) {
    if(!r.finishes)return r.fastest==0&&r.bestSurf==0&&r.bestStreak==0&&r.medal==0;
    return r.fastest>0&&r.medal>=1&&r.medal<=3&&r.bestStreak<=r.bestSurf&&
        (r.medal>=2?r.bestSurf>=20:r.bestSurf<20)&&
        (r.medal!=3||(r.bestSurf>=90&&r.bestStreak>=45));
}
inline bool passportNumber(std::istream& in,unsigned& out) {
    std::string token;if(!(in>>token)||token.empty())return false;
    auto v=std::from_chars(token.data(),token.data()+token.size(),out);
    return v.ec==std::errc{}&&v.ptr==token.data()+token.size();
}
inline bool readPassport(std::istream& in,Passport& dst) {
    std::string magic;unsigned version=0;
    if(!(in>>magic)||magic!="SCREEFALL-PB"||!passportNumber(in,version)||(version!=1&&version!=2))return false;
    // v1 stored exactly 35 original rows; v2 appends five Grand records.
    // The v1 reader initializes the added row to zero, never rewrites on read.
    Passport candidate{};
    const unsigned courses=version==1?oldPassportCourses:passportCourses;
    for(unsigned c=0;c<courses;++c)for(unsigned p=0;p<passportProfiles;++p){
        unsigned course=0,profile=0;auto& r=candidate[c][p];
        if(!passportNumber(in,course)||!passportNumber(in,profile)||course!=c||profile!=p||
            !passportNumber(in,r.finishes)||!passportNumber(in,r.fastest)||!passportNumber(in,r.bestSurf)||
            !passportNumber(in,r.bestStreak)||!passportNumber(in,r.medal)||!validPassportRecord(r))return false;
    }
    in>>std::ws;if(!in.eof()||in.bad())return false;
    dst=candidate;return true;
}
inline bool writePassport(std::ostream& out,const Passport& records) {
    for(const auto& row:records)for(const auto& r:row)if(!validPassportRecord(r))return false;
    out<<"SCREEFALL-PB 2\n";
    for(unsigned c=0;c<passportCourses;++c)for(unsigned p=0;p<passportProfiles;++p){
        const auto& r=records[c][p];
        out<<c<<' '<<p<<' '<<r.finishes<<' '<<r.fastest<<' '<<r.bestSurf<<' '<<r.bestStreak<<' '<<r.medal<<'\n';
    }
    return bool(out);
}
// Called once by View on the actual Ready/Riding -> Finished transition.
inline bool recordPassportFinish(PassportRecord& r,unsigned ticks,unsigned surf,unsigned streak) {
    if(!ticks||surf>ticks||streak>surf||!validPassportRecord(r))return false;
    if(r.finishes<std::numeric_limits<unsigned>::max())++r.finishes;
    if(!r.fastest||ticks<r.fastest)r.fastest=ticks;
    r.bestSurf=std::max(r.bestSurf,surf);r.bestStreak=std::max(r.bestStreak,streak);
    r.medal=std::max(r.medal,passportMedal(surf,streak));
    return true;
}
} // namespace screefall
