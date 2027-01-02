#include "screefall_retry_trail.h"
#include <iostream>
#include <stdexcept>
using namespace screefall;
void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
int main()try{
 RetryTrail t; Frame f; f.board={1,2,3};
 t.observe(f,true);check(t.current().points.empty(),"ready is not a riding receipt");
 f.result=Result::Riding;t.observe(f,false);
 f.ticks=1;f.board={2,3,4};t.observe(f,false);
 check(t.current().points.size()==1,"bounded sampling between fixed intervals");
 f.ticks=2;t.observe(f,true);
 check(t.current().points.size()==2&&t.current().points.back().contact==TrailContact::Flow,"actual flow transition retains immediate point");
 f.airborne=true; f.ticks=3;t.observe(f,true);
 check(t.current().points.back().contact==TrailContact::Air,"air cannot count as flow");
 f.ticks=3;f.board={90,91,92};t.observe(f,false);
 check(t.current().points.size()==3&&t.current().points.back().pos.x==2,"duplicate tick cannot rewrite history");
 f.ticks=4;f.board={3,4,5};f.airborne=false;f.result=Result::Wipeout;f.lossCause=LossCause::RockImpact;t.observe(f,false);
 check(t.current().points.size()==4&&t.current().end==Result::Wipeout&&t.current().cause==LossCause::RockImpact,"true final receipt");
 f.ticks=5;t.observe(f,false);check(t.current().points.size()==4,"terminal receipt frozen");
 check(!t.available(),"history unavailable until explicit retry");
 t.retry();check(t.available()&&t.previous().points.size()==4&&t.current().points.empty(),"actual failed attempt retained");
 check(t.previous().points.back().pos.x==3&&t.previous().points.back().pos.z==5,"last observed board position retained");
 t.retry();check(t.previous().cause==LossCause::RockImpact,"repeated ready retry does not erase history");
 f=Frame{};f.result=Result::Riding;t.observe(f,false);t.retry();
 check(t.previous().cause==LossCause::RockImpact,"single-point aborted launch does not erase useful line");
 f.ticks=0;t.observe(f,false);f.ticks=6;f.board={6,7,8};t.observe(f,false);t.retry();
 check(t.previous().end==Result::Riding&&t.previous().points.back().tick==6,"deliberate mid-run retry retained as partial run");
 t.clear();check(!t.available()&&t.current().points.empty(),"changed configuration clears both histories");
 f=Frame{};f.result=Result::Riding;f.board.x=std::numeric_limits<float>::infinity();t.observe(f,false);
 check(t.current().points.empty(),"nonfinite position rejected");
 f.board={0,0,0};for(unsigned i=0;i<RetryTrail::capacity+20;++i){f.ticks=i;f.airborne=(i%2)==1;t.observe(f,false);}
 check(t.current().points.size()==RetryTrail::capacity&&t.current().truncated,"capacity stays bounded");
 f.ticks=RetryTrail::capacity+20;f.result=Result::Finished;t.observe(f,false);t.retry();
 check(t.previous().end==Result::Finished&&t.previous().truncated&&t.previous().points.size()==RetryTrail::capacity,"truncated final outcome known, no invented endpoint");
 std::cout<<"Retry trail PASS: sampled historical positions, terminal/wipeout and midrun retry, stale/duplicate/ready and capacity controls.\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
