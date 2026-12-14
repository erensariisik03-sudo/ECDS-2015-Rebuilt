#include "core.hpp"
#include "network.hpp"
#include "ui.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
using namespace extreme;
static int checks=0;static void check(bool ok,const char*msg){if(!ok)throw std::runtime_error(msg);checks++;}
int main(int argc,char**argv){try{
 if(argc<2)throw std::runtime_error("world.bin required");std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t>b((std::istreambuf_iterator<char>(f)),{});auto scene=Scene::load(b);
 Simulation hs(scene),as(scene),bs(scene),late(scene);for(auto*s:{&hs,&as,&bs,&late})for(int i=max_players;i<max_cars;i++)s->cars[i].active=false;
 Network host,a,c,third;uint16_t port=uint16_t(47000+getpid()%1000);check(host.host(hs,port),"Create room");check(a.join(as,"127.0.0.1",port)&&c.join(bs,"127.0.0.1",port),"Two users join room");Controls drive;drive.throttle=1;drive.paint=2;drive.car_model=4;
 for(int i=0;i<100;i++){a.tick(as,drive,.02f);c.tick(bs,{},.02f);host.tick(hs,{},.02f);}
 check(a.mode()==Network::Mode::Client&&c.mode()==Network::Mode::Client,"Room connections established");check(!host.session_started()&&!a.session_started()&&!c.session_started(),"Room waits for host start");
 check(as.cars[c.player_id()].active&&bs.cars[a.player_id()].active,"Both clients receive each other's occupied seats");check(std::abs(hs.cars[a.player_id()].speed)<.001f,"Gas cannot drive while lobby is waiting");check(hs.cars[a.player_id()].paint==2,"Garage paint is replicated in waiting room");
 host.start_session();for(int i=0;i<120;i++){a.tick(as,drive,.02f);c.tick(bs,{},.02f);host.tick(hs,{},.02f);}
 check(a.session_started()&&c.session_started(),"Host start reaches every connected client");check(hs.cars[a.player_id()].speed>2,"Client gas drives after host starts");check(bs.cars[a.player_id()].paint==2,"Other client sees garage color during driving");
 check(hs.cars[a.player_id()].car_model==4&&bs.cars[a.player_id()].car_model==4,"0.23.0 remote player chosen car_model replicates to host and other clients");
 a.send_chat("HELLO!");
 for(int i=0;i<20;i++){a.tick(as,drive,.02f);c.tick(bs,{},.02f);host.tick(hs,{},.02f);}
 check(!host.chat_messages().empty()&&host.chat_messages().back().text=="HELLO!","0.23.0 client chat message reaches host");
 check(!c.chat_messages().empty()&&c.chat_messages().back().text=="HELLO!","0.23.0 host broadcasts chat message to other clients");
 host.send_chat("RACE?");
 for(int i=0;i<20;i++){a.tick(as,drive,.02f);c.tick(bs,{},.02f);host.tick(hs,{},.02f);}
 check(a.chat_messages().size()>=2&&a.chat_messages().back().text=="RACE?","0.23.0 host chat message reaches clients");
 check(third.join(late,"127.0.0.1",port),"Late join starts");for(int i=0;i<40;i++){a.tick(as,{},.02f);c.tick(bs,{},.02f);third.tick(late,{},.02f);host.tick(hs,{},.02f);}
 check(third.mode()==Network::Mode::Client&&third.session_started(),"Late join inherits started session");check(length(late.cars[third.player_id()].position-hs.cars[0].position)<15,"Late join spawns near host in chosen area");
 // 0.24.0: Host-seeded deterministic local NPC traffic (same car_model, paint, route, zero jitter)
 {
  Simulation nhs(scene),ncs(scene);
  Network nh,nc;uint16_t np=uint16_t(48000+getpid()%1000);
  check(nh.host(nhs,np)&&nc.join(ncs,"127.0.0.1",np),"0.24.0 NPC sync room opens");
  nh.start_session();
  for(int i=0;i<60;i++){nc.tick(ncs,{},.02f);nh.tick(nhs,{},.02f);}
  check(ncs.cars[max_players].active,"0.24.0 Host-seeded NPC active on client");
  check(ncs.cars[max_players].car_model==nhs.cars[max_players].car_model&&ncs.cars[max_players].paint==nhs.cars[max_players].paint,"0.24.0 NPC model & paint match Host");
  check(ncs.cars[max_players].route==nhs.cars[max_players].route,"0.24.0 NPC route matches Host");
  check(length(ncs.cars[max_players].position-nhs.cars[max_players].position)<2.0f,"0.24.0 Local NPC AI stays aligned with Host");
 }
 // 0.24.0: Gas & Brake pedals shifted left for comfortable right-edge margin
 {
  UiState us;us.menu=Driving;auto btns=ui_buttons(us,1280.f,false);
  Rect gas{},brake{};
  for(const auto& bt:btns){if(bt.action==13)gas=bt.rect;if(bt.action==12)brake=bt.rect;}
  check(gas.x+gas.w<=1215.f&&brake.x+brake.w<gas.x,"0.24.0 Gas and Brake pedals shifted left with clean margin");
 }
 host.offline(hs);check(!host.session_started()&&!hs.cars[1].active&&!hs.cars[2].active,"Leaving room clears session and seats");
 std::cout<<"PASS "<<checks<<" lobby checks: 2-client seats, waiting, host start, paint, late join, leave\n";return 0;
 }catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}}
