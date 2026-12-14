#include "core.hpp"
#include "network.hpp"
#include <arpa/inet.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

using namespace extreme;
static int checks=0;
static void check(bool pass,const char* message){if(!pass)throw std::runtime_error(message);checks++;}
static Scene flat_scene(){
 Scene s;s.spawn={0,.1f,0};s.spawn_yaw=0;s.routes={{{-40,0,-30},{0,0,-30},{40,0,-30},{40,0,30},{0,0,30},{-40,0,30}}};
 s.collision={{{-200,0,-200},{200,0,200},{200,0,-200}},{{-200,0,-200},{-200,0,200},{200,0,200}}};return s;
}
int main(int argc,char**argv){try{
 check(argc>1,"Pass world.bin path");std::ifstream f(argv[1],std::ios::binary);check(bool(f),"Asset exists");std::vector<uint8_t>b((std::istreambuf_iterator<char>(f)),{});
 auto scene=Scene::load(b);check(scene.routes.size()==20,"Recovered 20 original routes");check(scene.meshes.size()>1000,"Recovered world and car geometry");check(scene.collision.size()>160000,"Collision mesh exists");check(scene.materials.size()>30,"Original materials exist");
 int textured=0;for(auto&m:scene.materials)if(!m.texture.empty())textured++;check(textured>30,"Texture references retained");
 bool rejected=false;try{auto t=b;t.resize(t.size()/2);Scene::load(t);}catch(const std::exception&){rejected=true;}check(rejected,"Truncated assets rejected");
 Simulation actual(scene);float ground=actual.world.ground_height(scene.spawn);check(ground>-10&&ground<2,"Actual road under spawn");
 std::array<Controls,max_players> input{};input[0].throttle=.5f;Vec3 start=actual.cars[0].position;
 for(int k=0;k<150;k++)actual.tick(input,1.f/60);
 check(finite(actual.cars[0].position),"Actual city drive remains finite");check(length(actual.cars[0].position-start)>1,"Actual city car moves");check(actual.cars[0].position.y>-15,"Actual city ground collision");
 auto flat=flat_scene();Simulation sim(flat);for(int i=max_players;i<max_cars;i++)sim.cars[i].active=false;input[0]={1,0,false,false};
 for(int k=0;k<300;k++)sim.tick(input,1.f/60);
 check(sim.cars[0].speed>8,"Throttle accelerates");check(sim.cars[0].position.z<-20,"Car advances along heading");check(std::abs(sim.cars[0].position.y)<.1f&&sim.cars[0].grounded[0]&&sim.cars[0].grounded[3],"Four-wheel suspension supports car on road");
 input[0]={0,0,true,false};for(int k=0;k<480;k++)sim.tick(input,1.f/60);check(std::abs(sim.cars[0].speed)<.05f,"Handbrake stops car");
 input[0]={-1,0,false,false};for(int k=0;k<180;k++)sim.tick(input,1.f/60);check(sim.cars[0].speed<-2,"Reverse works");
 Vec3 reset_start=sim.cars[0].position;float reset_speed=sim.cars[0].speed;uint32_t rv0=sim.cars[0].reset_version;input[0]={0,0,false,true};sim.tick(input,1.f/60);check(sim.cars[0].position.y>=reset_start.y+2.9f&&std::abs(sim.cars[0].speed-reset_speed)<.35f&&sim.cars[0].reset_version==rv0+1,"Upright lifts car +3m, retains momentum & triggers instant camera snap");
 sim.cars[0].position=sim.checkpoints[0];input[0]={};sim.tick(input,1.f/60);check(sim.cars[0].score==100&&sim.cars[0].checkpoint==1,"Checkpoint awards exactly one progress step");sim.restart_mission();check(sim.cars[0].score==0&&sim.mission_time==180,"Mission restart resets progress");
 Scene walls=flat_scene();walls.collision.push_back({{-10,0,-10},{10,4,-10},{10,0,-10}});walls.collision.push_back({{-10,0,-10},{-10,4,-10},{10,4,-10}});Simulation blocked(walls);for(int i=max_players;i<max_cars;i++)blocked.cars[i].active=false;input[0]={1,0,false,false};for(int k=0;k<600;k++)blocked.tick(input,1.f/60);check(blocked.cars[0].position.z> -10,"Car does not tunnel through city wall at low speed");
 Simulation host_sim(flat),client_sim(flat),client2_sim(flat);Network host,client,client2;uint16_t port=uint16_t(46000+(getpid()%1000));check(host.host(host_sim,port),"LAN host socket opens");check(client.join(client_sim,"127.0.0.1",port),"Client starts handshake");check(client2.join(client2_sim,"127.0.0.1",port),"Second client starts handshake");
 host.start_session();
 Vec3 npc_start=host_sim.cars[max_players].position;
 for(int k=0;k<360;k++){client.tick(client_sim,{.6f,0,false,false},1.f/60);client2.tick(client2_sim,{.3f,.1f,false,false},1.f/60);host.tick(host_sim,{},1.f/60);}
 client.tick(client_sim,{},1.f/60);client2.tick(client2_sim,{},1.f/60);
 check(client.mode()==Network::Mode::Client&&client2.mode()==Network::Mode::Client,"Two clients connect to authoritative host");check(client.player_id()!=client2.player_id(),"Peers get distinct player IDs");
 check(host_sim.cars[client.player_id()].active&&host_sim.cars[client2.player_id()].active,"Host owns both players");check(host_sim.cars[client.player_id()].speed>1,"Remote input advances host-side simulation");
 check(length(client_sim.cars[max_players].position-host_sim.cars[max_players].position)<2,"Host NPC state reaches clients");check(length(host_sim.cars[max_players].position-npc_start)>1,"NPC traffic moves on recovered-style routes");
 check(!client.join(client_sim,"invalid-host",port),"Invalid IPv4 rejected");
 int bad=socket(AF_INET,SOCK_DGRAM,0);sockaddr_in dest{};dest.sin_family=AF_INET;dest.sin_port=htons(port);inet_pton(AF_INET,"127.0.0.1",&dest.sin_addr);uint8_t noise[1500]{};
 sendto(bad,noise,sizeof(noise),0,reinterpret_cast<sockaddr*>(&dest),sizeof(dest));close(bad);host.tick(host_sim,{},1.f/60);check(host.mode()==Network::Mode::Host,"Malformed packet does not crash host");
 for(int k=0;k<330;k++)host.tick(host_sim,{},1.f/60);check(!host_sim.cars[client2.player_id()].active,"Timed-out peer removed");
 std::cout<<"PASS "<<checks<<" checks: city assets, textures, driving, gravity, walls, mission, reverse, reset, two-client LAN, NPC replication, malformed packet, disconnect\n";
 return 0;
 }catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}}
