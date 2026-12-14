#include "network.hpp"
#include "car_catalog.hpp"
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <random>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

namespace extreme {
namespace {
constexpr uint32_t magic=0x31584e45;constexpr uint16_t protocol=5;
enum Kind:uint16_t {Join=1,Welcome=2,ClientState=3,PlayerSync=4,Beacon=5,Chat=6,NpcSync=7};
struct Writer {
 std::vector<uint8_t> d;
 void u8(uint8_t x){d.push_back(x);}void u16(uint16_t x){u8(x&255);u8(x>>8);}void u32(uint32_t x){for(int k=0;k<4;k++)u8(uint8_t(x>>(k*8)));}
 void u64(uint64_t x){u32(uint32_t(x));u32(uint32_t(x>>32));}void f32(float x){uint32_t v;std::memcpy(&v,&x,4);u32(v);}
 void str(const std::string& s,size_t max_len){
  size_t n=std::min(s.size(),max_len);u8(uint8_t(n));
  for(size_t i=0;i<n;i++)u8(uint8_t(s[i]));
 }
 Writer(Kind kind,uint32_t seq){u32(magic);u16(protocol);u16(kind);u32(seq);}
};
struct Reader {
 const uint8_t* d;size_t n,at=0;uint8_t u8(){if(at==n)throw std::runtime_error("packet");return d[at++];}
 uint16_t u16(){auto a=u8();return uint16_t(a|uint16_t(u8())<<8);}uint32_t u32(){uint32_t x=0;for(int k=0;k<4;k++)x|=uint32_t(u8())<<(k*8);return x;}
 uint64_t u64(){uint64_t a=u32();return a|(uint64_t(u32())<<32);}float f32(){uint32_t x=u32();float f;std::memcpy(&f,&x,4);if(!std::isfinite(f))throw std::runtime_error("float");return f;}
 std::string str(size_t max_len){
  size_t len=u8();if(len>max_len||at+len>n)throw std::runtime_error("str");
  std::string out(reinterpret_cast<const char*>(d+at),len);at+=len;return out;
 }
};
void write_player_car(Writer& w,const Car& c){
 w.u8(c.active?1:0);
 w.f32(c.position.x);w.f32(c.position.y);w.f32(c.position.z);
 w.f32(c.velocity.x);w.f32(c.velocity.y);w.f32(c.velocity.z);
 w.f32(c.yaw);w.f32(c.speed);w.f32(c.distance);w.f32(c.odometer);
 w.f32(c.steering);w.u8(uint8_t(clamp(c.gear,-1,1)+1));
 w.f32(c.steer_left);w.f32(c.steer_right);
 w.f32(c.engine.rpm);w.u8(uint8_t(clamp(c.engine.gear,-1,6)+1));
 w.u8(std::min<uint8_t>(c.paint,9));
 w.u8(uint8_t(clamp(int(c.car_model),0,original::playable_car_count-1)));
 w.u32(c.checkpoint);w.u32(c.score);
}
bool read_player_car(Reader& r,Car& c){
 auto active=r.u8();c.active=active!=0;
 c.position={r.f32(),r.f32(),r.f32()};
 c.velocity={r.f32(),r.f32(),r.f32()};
 c.yaw=r.f32();c.speed=r.f32();c.distance=r.f32();c.odometer=r.f32();
 c.steering=r.f32();c.gear=int(r.u8())-1;
 c.steer_left=r.f32();c.steer_right=r.f32();
 c.engine.rpm=r.f32();c.engine.gear=int(r.u8())-1;
 c.paint=r.u8();c.car_model=r.u8();
 c.checkpoint=r.u32();c.score=r.u32();
 if(active>1||std::abs(c.position.x)>5000||std::abs(c.position.y)>5000||std::abs(c.position.z)>5000)return false;
 if(std::abs(c.velocity.x)>160||std::abs(c.velocity.y)>160||std::abs(c.velocity.z)>160)return false;
 if(std::abs(c.speed)>140||std::abs(c.steering)>1.05f||c.gear<-1||c.gear>1)return false;
 if(std::abs(c.steer_left)>1.05f||std::abs(c.steer_right)>1.05f||c.engine.rpm<0||c.engine.rpm>10000)return false;
 if(c.engine.gear<-1||c.engine.gear>6||c.paint>9||c.car_model>=original::playable_car_count)return false;
 return true;
}
uint64_t random_id(){std::random_device r;uint64_t x=(uint64_t(r())<<32)|r();return x?x:1;}
bool newer(uint32_t a,uint32_t b){return static_cast<int32_t>(a-b)>0;}
sockaddr_in socket_address(Network::Address a){sockaddr_in s{};s.sin_family=AF_INET;s.sin_addr.s_addr=a.ip;s.sin_port=a.port;return s;}
std::string sanitize_chat(const std::string& in){
 std::string out;out.reserve(std::min<size_t>(in.size(),48));
 for(unsigned char ch:in){
  if(ch>=32&&ch<=126)out.push_back(char(ch));
  if(out.size()>=48)break;
 }
 while(!out.empty()&&out.front()==' ')out.erase(out.begin());
 while(!out.empty()&&out.back()==' ')out.pop_back();
 return out;
}
}

Network::~Network(){if(socket_>=0)::close(socket_);close_discovery();}
bool Network::open(uint16_t port){
 if(socket_>=0)::close(socket_);socket_=::socket(AF_INET,SOCK_DGRAM,0);if(socket_<0)return false;
 int reuse=1;setsockopt(socket_,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof(reuse));
 int flags=fcntl(socket_,F_GETFL,0);if(flags<0||fcntl(socket_,F_SETFL,flags|O_NONBLOCK)<0){::close(socket_);socket_=-1;return false;}
 sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_ANY);addr.sin_port=htons(port);
 if(bind(socket_,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))<0){::close(socket_);socket_=-1;return false;}return true;
}
bool Network::open_discovery(bool bind_port){
 if(disc_socket_>=0)return true;
 disc_socket_=::socket(AF_INET,SOCK_DGRAM,0);
 if(disc_socket_<0)return false;
 int one=1;
 setsockopt(disc_socket_,SOL_SOCKET,SO_REUSEADDR,&one,sizeof(one));
#ifdef SO_REUSEPORT
 setsockopt(disc_socket_,SOL_SOCKET,SO_REUSEPORT,&one,sizeof(one));
#endif
 setsockopt(disc_socket_,SOL_SOCKET,SO_BROADCAST,&one,sizeof(one));
 int flags=fcntl(disc_socket_,F_GETFL,0);
 if(flags<0||fcntl(disc_socket_,F_SETFL,flags|O_NONBLOCK)<0){close_discovery();return false;}
 if(bind_port){
  sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_ANY);addr.sin_port=htons(discovery_port);
  if(bind(disc_socket_,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))<0){close_discovery();return false;}
 }
 return true;
}
void Network::close_discovery(){if(disc_socket_>=0){::close(disc_socket_);disc_socket_=-1;}}

void Network::offline(Simulation& sim){
 started_=false;npc_seeded_=false;if(socket_>=0)::close(socket_);socket_=-1;close_discovery();
 mode_=Mode::Offline;player_id_=0;peers_={};targets_={};chat_.clear();last_chat_time_=-100.0;
 for(int i=1;i<max_players;i++)sim.cars[i].active=false;
 sim.cars[0].active=true;status_="OFFLINE";
}
bool Network::host(Simulation& sim,uint16_t port){
 offline(sim);if(!open(port)){status_="HOST PORT BUSY";return false;}
 host_port_=port;mode_=Mode::Host;clock_=0;rt_clock_=0;last_send_=-1;last_rt_send_=-1;last_npc_send_=-10.0;last_beacon_=-10.0;
 open_discovery(false);
 status_="HOST "+local_ip();return true;
}
bool Network::join(Simulation& sim,const std::string& ip,uint16_t port){
 offline(sim);in_addr address{};if(inet_pton(AF_INET,ip.c_str(),&address)!=1){status_="INVALID IPV4";return false;}
 if(!open(0)){status_="NETWORK ERROR";return false;}
 server_={address.s_addr,htons(port)};nonce_=random_id();token_=0;sequence_=0;last_snapshot_=0;
 clock_=0;rt_clock_=0;last_send_=-1;last_rt_send_=-1;last_receive_=0;npc_seeded_=false;
 mode_=Mode::Connecting;status_="CONNECTING "+ip;return true;
}
void Network::send(const std::vector<uint8_t>& bytes,Address a){
 if(socket_<0||bytes.size()>1400)return;
 auto s=socket_address(a);sendto(socket_,bytes.data(),bytes.size(),0,reinterpret_cast<sockaddr*>(&s),sizeof(s));
}
void Network::welcome(int id,const Simulation& sim){
 auto&p=peers_[id];
 Writer w(Welcome,0);
 w.u64(p.nonce);w.u64(p.token);w.u32(uint32_t(id));w.u8(started_?1:0);
 Vec3 sp=sim.cars[id].position;
 w.f32(sp.x);w.f32(sp.y);w.f32(sp.z);w.f32(sim.cars[id].yaw);
 send(w.d,p.address);
}

void Network::append_chat(int sender_id,const std::string& text){
 auto clean=sanitize_chat(text);if(clean.empty())return;
 chat_.push_back({clamp(sender_id,0,max_players-1),clean,clock_});
 if(chat_.size()>24)chat_.erase(chat_.begin());
 chat_seq_++;last_chat_time_=clock_;
}
void Network::broadcast_chat(int sender_id,const std::string& text){
 for(int id=1;id<max_players;id++)if(peers_[id].used){
  Writer w(Chat,++sequence_);w.u64(peers_[id].token);w.u8(uint8_t(clamp(sender_id,0,max_players-1)));w.str(text,48);
  send(w.d,peers_[id].address);
 }
}
void Network::send_chat(const std::string& text){
 auto clean=sanitize_chat(text);if(clean.empty())return;
 if(mode_==Mode::Host){
  append_chat(0,clean);
  broadcast_chat(0,clean);
 }else if(mode_==Mode::Client){
  Writer w(Chat,++sequence_);w.u64(token_);w.u8(uint8_t(player_id_));w.str(clean,48);
  send(w.d,server_);
 }
}

void Network::broadcast_beacon(const Simulation& sim){
 if(disc_socket_<0&&!open_discovery(false))return;
 uint8_t active_players=1;
 for(int i=1;i<max_players;i++)if(peers_[i].used)active_players++;
 Writer w(Beacon,sequence_);
 w.u16(host_port_);w.u8(active_players);w.u8(uint8_t(max_players));w.u8(started_?1:0);
 w.u8(uint8_t(clamp(int(sim.cars[0].car_model),0,original::playable_car_count-1)));
 w.str("HOST "+local_ip(),32);
 auto send_to=[&](uint32_t ip_net){
  sockaddr_in dst{};dst.sin_family=AF_INET;dst.sin_port=htons(discovery_port);dst.sin_addr.s_addr=ip_net;
  sendto(disc_socket_,w.d.data(),w.d.size(),0,reinterpret_cast<sockaddr*>(&dst),sizeof(dst));
 };
 send_to(htonl(INADDR_BROADCAST));
 ifaddrs* list=nullptr;
 if(getifaddrs(&list)==0){
  for(auto*p=list;p;p=p->ifa_next){
   if(!p->ifa_addr||p->ifa_addr->sa_family!=AF_INET)continue;
   if((p->ifa_flags&IFF_LOOPBACK)||!(p->ifa_flags&IFF_UP))continue;
   if((p->ifa_flags&IFF_BROADCAST)&&p->ifa_broadaddr&&p->ifa_broadaddr->sa_family==AF_INET){
    auto*b=reinterpret_cast<sockaddr_in*>(p->ifa_broadaddr);
    if(b->sin_addr.s_addr!=0&&b->sin_addr.s_addr!=htonl(INADDR_BROADCAST))send_to(b->sin_addr.s_addr);
   }
  }
  freeifaddrs(list);
 }
}

void Network::poll_discovery(float dt){
 disc_clock_+=clamp(dt,0.f,0.1f);
 if(mode_!=Mode::Offline)return;
 if(disc_socket_<0&&!open_discovery(true))return;
 for(int budget=0;budget<32;budget++){
  std::array<uint8_t,256> buf{};sockaddr_in addr{};socklen_t len=sizeof(addr);
  auto sz=recvfrom(disc_socket_,buf.data(),buf.size(),0,reinterpret_cast<sockaddr*>(&addr),&len);
  if(sz<0){if(errno==EAGAIN||errno==EWOULDBLOCK)break;return;}
  if(sz<18)continue;
  try{
   Reader r{buf.data(),static_cast<size_t>(sz)};
   if(r.u32()!=magic||r.u16()!=protocol||r.u16()!=Beacon)continue;
   (void)r.u32();
   uint16_t port=r.u16();uint8_t pl=r.u8(),mp=r.u8(),st=r.u8(),cm=r.u8();
   std::string nm=r.str(32);
   if(port==0||mp==0||cm>=original::playable_car_count)continue;
   char ip_txt[INET_ADDRSTRLEN]{};
   inet_ntop(AF_INET,&addr.sin_addr,ip_txt,sizeof(ip_txt));
   std::string ip_str(ip_txt);
   bool updated=false;
   for(auto& rm:rooms_){
    if(rm.ip==ip_str&&rm.port==port){
     rm.name=nm;rm.players=pl;rm.max_players_count=mp;rm.started=(st!=0);rm.host_car_model=cm;rm.last_seen=disc_clock_;
     updated=true;break;
    }
   }
   if(!updated&&rooms_.size()<8){
    rooms_.push_back({ip_str,port,nm,pl,mp,st!=0,cm,disc_clock_});
   }
  }catch(const std::exception&){continue;}
 }
 rooms_.erase(std::remove_if(rooms_.begin(),rooms_.end(),[&](const DiscoveredRoom& rm){return disc_clock_-rm.last_seen>3.5;}),rooms_.end());
}

void Network::send_player_sync(const Simulation& sim){
 for(int id=1;id<max_players;id++)if(peers_[id].used){
  Writer w(PlayerSync,sequence_);
  w.u64(peers_[id].token);
  w.f32(sim.mission_time);w.u32(sim.mission_number);w.u8(started_?1:0);
  for(int i=0;i<max_players;i++)write_player_car(w,sim.cars[i]);
  send(w.d,peers_[id].address);
 }
}

void Network::send_client_state(const Simulation& sim){
 if(mode_!=Mode::Client||player_id_<=0||player_id_>=max_players)return;
 Writer w(ClientState,++sequence_);
 w.u64(token_);
 write_player_car(w,sim.cars[player_id_]);
 send(w.d,server_);
}

void Network::send_npc_sync(const Simulation& sim,int only_peer){
 for(int id=1;id<max_players;id++){
  if(only_peer>=0&&id!=only_peer)continue;
  if(!peers_[id].used)continue;
  Writer w(NpcSync,sequence_);
  w.u64(peers_[id].token);
  for(int i=max_players;i<max_cars;i++){
   const auto& c=sim.cars[i];
   w.u8(c.active?1:0);
   w.u8(uint8_t(c.car_model%original::npc_car_count));
   w.u8(std::min<uint8_t>(c.paint,9));
   w.u16(uint16_t(c.route&0xffffu));
   w.u16(uint16_t(c.node&0xffffu));
   w.f32(c.position.x);w.f32(c.position.y);w.f32(c.position.z);
   w.f32(c.yaw);w.f32(c.speed);w.f32(c.stun_timer);
  }
  send(w.d,peers_[id].address);
 }
}

void Network::smooth_remote_players(Simulation& sim,float dt){
 dt=clamp(dt,0.f,.05f);
 float k_pos=1.f-std::exp(-20.f*dt);
 float k_rot=1.f-std::exp(-20.f*dt);
 for(int i=0;i<max_players;i++){
  if(i==player_id_||!sim.cars[i].active||!targets_[i].valid)continue;
  auto& c=sim.cars[i];auto& t=targets_[i];
  c.snapshot_pose();
  t.age+=dt;
  // Packet-loss-resilient dead-reckoning: smoothly extrapolates velocity & yaw_rate up to 0.28s
  // with gentle exponential damping so brief Wi-Fi drops never freeze or snap remote cars.
  if(t.age<0.28f){
   float damp=std::exp(-2.5f*t.age);
   Vec3 v=(length(t.vel)>0.15f)?t.vel:(forward(t.yaw)*t.speed);
   t.pos=t.pos+v*(dt*damp);
   t.yaw=angle_wrap(t.yaw+t.yaw_rate*(dt*damp));
   t.distance+=t.speed*(dt*damp);
  }
  c.position=lerp(c.position,t.pos,k_pos);
  c.velocity=lerp(c.velocity,t.vel,k_pos);
  c.yaw=angle_wrap(c.yaw+angle_wrap(t.yaw-c.yaw)*k_rot);
  c.speed+=(t.speed-c.speed)*k_pos;
  c.steering+=(t.steering-c.steering)*k_rot;
  c.steer_left+=(t.steer_left-c.steer_left)*k_rot;
  c.steer_right+=(t.steer_right-c.steer_right)*k_rot;
  c.distance+=(t.distance-c.distance)*k_pos;
  c.rotation=slerp(c.rotation,from_yaw_pitch(c.yaw,0.f),k_rot);
 }
}

void Network::receive(Simulation& sim){
 auto ingest_remote=[&](int i,const Car& next){
  auto& cur=sim.cars[i];
  auto& tgt=targets_[i];
  double now=std::max(clock_,rt_clock_);
  float dt_rx=float(now-tgt.last_rx_time);
  if(tgt.valid&&dt_rx>0.002f&&dt_rx<0.35f){
   float yr=angle_wrap(next.yaw-tgt.yaw)/dt_rx;
   tgt.yaw_rate=tgt.yaw_rate*0.5f+clamp(yr,-4.f,4.f)*0.5f;
  }else{
   tgt.yaw_rate=0.f;
  }
  tgt.pos=next.position;tgt.vel=next.velocity;tgt.yaw=next.yaw;tgt.speed=next.speed;
  tgt.steering=next.steering;tgt.steer_left=next.steer_left;tgt.steer_right=next.steer_right;tgt.distance=next.distance;
  tgt.valid=next.active;tgt.age=0.f;tgt.last_rx_time=now;
  if(!cur.active||!next.active||length(cur.position-next.position)>12.f){
   cur=next;
   cur.rotation=from_yaw_pitch(cur.yaw,0.f);
   cur.snapshot_pose();
  }else{
   cur.active=next.active;
   cur.paint=next.paint;
   cur.car_model=next.car_model;
   cur.gear=next.gear;
   cur.engine=next.engine;
   cur.odometer=next.odometer;
   cur.checkpoint=next.checkpoint;
   cur.score=next.score;
  }
 };

 for(int budget=0;budget<128;budget++){
  std::array<uint8_t,1401> bytes{};sockaddr_in addr{};socklen_t len=sizeof(addr);
  auto size=recvfrom(socket_,bytes.data(),bytes.size(),0,reinterpret_cast<sockaddr*>(&addr),&len);
  if(size<0){if(errno==EAGAIN||errno==EWOULDBLOCK)break;return;}
  if(size<12||size>1400)continue;
  Address source{addr.sin_addr.s_addr,addr.sin_port};
  try{
   Reader r{bytes.data(),static_cast<size_t>(size)};
   if(r.u32()!=magic||r.u16()!=protocol)continue;
   uint16_t kind=r.u16();uint32_t seq=r.u32();
   if(mode_==Mode::Host){
    if(kind==Join){
     uint64_t nonce=r.u64();if(r.at!=r.n||!nonce)continue;
     int slot=-1;
     for(int i=1;i<max_players;i++)if(peers_[i].used&&peers_[i].address==source){slot=i;break;}
     if(slot<0)for(int i=1;i<max_players;i++)if(!peers_[i].used){slot=i;break;}
     if(slot<0)continue;
     auto&p=peers_[slot];
     if(!p.used||p.nonce!=nonce){
      p={};p.used=true;p.address=source;p.nonce=nonce;p.token=random_id();
      targets_[slot]={};
      sim.cars[slot].active=true;sim.reset_car(slot);
      sim.cars[slot].position=sim.cars[0].position+Vec3{float(slot)*3.f,0.f,0.f};
      sim.cars[slot].yaw=sim.cars[0].yaw;
      sim.cars[slot].rotation=from_yaw_pitch(sim.cars[slot].yaw,0.f);
      sim.cars[slot].snapshot_pose();
      sim.teleport_car(slot);
     }
     p.seen=clock_;
     welcome(slot,sim);
     send_npc_sync(sim,slot);
    }else if(kind==ClientState){
     uint64_t token=r.u64();
     Car next{};
     if(!read_player_car(r,next)||r.at!=r.n)continue;
     for(int i=1;i<max_players;i++){
      auto&p=peers_[i];
      if(!p.used||!(p.address==source)||token!=p.token||!newer(seq,p.sequence))continue;
      p.sequence=seq;p.seen=clock_;
      if(!started_){
       // Waiting room: allow paint & car_model preview, keep car parked
       next.position=sim.cars[i].position;next.velocity={};next.speed=0.f;next.yaw=sim.cars[i].yaw;
      }
      next.active=true;
      ingest_remote(i,next);
      break;
     }
    }else if(kind==Chat){
     uint64_t token=r.u64();(void)r.u8();std::string txt=r.str(48);if(r.at!=r.n)continue;
     for(int i=1;i<max_players;i++){
      auto&p=peers_[i];if(!p.used||!(p.address==source)||token!=p.token)continue;
      p.seen=clock_;auto clean=sanitize_chat(txt);
      if(!clean.empty()){append_chat(i,clean);broadcast_chat(i,clean);}
      break;
     }
    }
   }else if((mode_==Mode::Connecting||mode_==Mode::Client)&&source==server_){
    if(kind==Welcome){
     uint64_t nonce=r.u64(),token=r.u64();uint32_t id=r.u32();uint8_t st=r.u8();
     Vec3 sp{r.f32(),r.f32(),r.f32()};float syaw=r.f32();
     if(r.at!=r.n||nonce!=nonce_||!token||id==0||id>=max_players||st>1)continue;
     if(std::abs(sp.x)>5000||std::abs(sp.y)>5000||std::abs(sp.z)>5000)continue;
     bool first_welcome=(mode_==Mode::Connecting);
     token_=token;player_id_=int(id);mode_=Mode::Client;started_=(st!=0);
     last_receive_=clock_;status_="LAN PLAYER "+std::to_string(id+1);
     if(first_welcome){
      for(int i=0;i<max_players;i++)sim.cars[i].active=(i==0||i==player_id_);
      auto& own=sim.cars[player_id_];
      sim.reset_car(player_id_);
      own.active=true;own.position=sp;own.yaw=syaw;own.velocity={};own.speed=0.f;
      own.rotation=from_yaw_pitch(syaw,0.f);own.snapshot_pose();
      sim.teleport_car(player_id_);
     }
    }else if(kind==Chat&&mode_==Mode::Client){
     uint64_t token=r.u64();uint8_t sid=r.u8();std::string txt=r.str(48);
     if(r.at!=r.n||token!=token_||sid>=max_players)continue;
     append_chat(int(sid),txt);last_receive_=clock_;
    }else if(kind==PlayerSync&&mode_==Mode::Client){
     uint64_t token=r.u64();if(token!=token_||!newer(seq,last_snapshot_))continue;
     float mission=r.f32();uint32_t mission_number=r.u32();auto started=r.u8();
     if(started>1||mission<0||mission>180)continue;
     std::array<Car,max_players> incoming{};bool valid=true;
     for(int i=0;i<max_players;i++)if(!read_player_car(r,incoming[i]))valid=false;
     if(!valid||r.at!=r.n)continue;
     for(int i=0;i<max_players;i++){
      if(i==player_id_)continue; // Zero-lag client-authoritative local car: never overwrite own car!
      ingest_remote(i,incoming[i]);
     }
     sim.mission_time=mission;sim.mission_number=mission_number;started_=started!=0;
     last_snapshot_=seq;last_receive_=clock_;
    }else if(kind==NpcSync&&mode_==Mode::Client){
     uint64_t token=r.u64();if(token!=token_)continue;
     struct NpcEntry {uint8_t active,cm,paint;uint16_t route,node;Vec3 pos;float yaw,speed,stun;};
     std::array<NpcEntry,npc_count> entries{};bool valid=true;
     for(int k=0;k<npc_count;k++){
      auto& e=entries[k];
      e.active=r.u8();e.cm=r.u8();e.paint=r.u8();e.route=r.u16();e.node=r.u16();
      e.pos={r.f32(),r.f32(),r.f32()};e.yaw=r.f32();e.speed=r.f32();e.stun=r.f32();
      if(e.active>1||e.cm>=original::npc_car_count||e.paint>9||std::abs(e.pos.x)>5000||std::abs(e.pos.y)>5000||std::abs(e.pos.z)>5000||std::abs(e.speed)>100||e.stun<0.f||e.stun>20.f)valid=false;
     }
     if(!valid||r.at!=r.n)continue;
     for(int k=0;k<npc_count;k++){
      int i=max_players+k;
      const auto& e=entries[k];
      auto& c=sim.cars[i];
      bool was_active=c.active;
      c.car_model=e.cm;c.paint=e.paint;
      if(!e.active){c.active=false;continue;}
      float dist=length(c.position-e.pos);
      if(!was_active||!npc_seeded_||c.route!=e.route||(e.stun>0.f&&c.stun_timer<=0.f)||dist>10.f){
       c.active=true;c.route=e.route;c.node=e.node;c.direction=1;
       c.position=e.pos;c.yaw=e.yaw;c.speed=e.speed;c.stun_timer=e.stun;
       c.velocity=forward(e.yaw)*e.speed;c.angular={};
       c.rotation=from_yaw_pitch(e.yaw,0.f);
       c.snapshot_pose();
       sim.teleport_car(i);
      }else if(dist>1.2f){
       // Gentle drift correction without snapping: keeps local NPC AI buttery smooth at native FPS!
       c.position=lerp(c.position,e.pos,0.18f);
       c.yaw=angle_wrap(c.yaw+angle_wrap(e.yaw-c.yaw)*0.18f);
       c.speed+=(e.speed-c.speed)*0.18f;
       c.node=e.node;
       c.rotation=from_yaw_pitch(c.yaw,0.f);
      }
     }
     npc_seeded_=true;
     last_receive_=clock_;
    }
   }
  }catch(const std::exception&){continue;}
 }
}

void Network::pump_realtime(Simulation& sim,float dt){
 if(mode_==Mode::Offline)return;
 rt_clock_+=clamp(dt,0.f,.05f);
 receive(sim);
 if(mode_==Mode::Host){
  if(rt_clock_-last_rt_send_>=sync_interval){
   sequence_++;send_player_sync(sim);last_rt_send_=rt_clock_;last_send_=clock_;
  }
 }else if(mode_==Mode::Client){
  if(rt_clock_-last_rt_send_>=sync_interval){
   send_client_state(sim);last_rt_send_=rt_clock_;last_send_=clock_;
  }
 }
}

void Network::tick(Simulation& sim,Controls input,float dt){
 dt=clamp(dt,0.f,.05f);clock_+=dt;
 if(mode_==Mode::Offline){std::array<Controls,max_players> all{};all[0]=input;sim.tick(all,dt);return;}
 receive(sim);
 if(mode_==Mode::Host){
  for(int i=1;i<max_players;i++)if(peers_[i].used&&clock_-peers_[i].seen>5.0){peers_[i]={};targets_[i]={};sim.cars[i].active=false;}
  Controls local_in=input;
  if(!started_){auto paint=local_in.paint;auto cm=local_in.car_model;local_in={};local_in.paint=paint;local_in.car_model=cm;}
  sim.tick_local_mp(0,local_in,dt,true);
  smooth_remote_players(sim,dt);
  if(clock_-last_send_>=sync_interval){sequence_++;send_player_sync(sim);last_send_=clock_;}
  if(clock_-last_npc_send_>=2.0){send_npc_sync(sim);last_npc_send_=clock_;}
  if(clock_-last_beacon_>=0.65){broadcast_beacon(sim);last_beacon_=clock_;}
 }else if(mode_==Mode::Connecting){
  if(clock_-last_send_>.5){Writer w(Join,0);w.u64(nonce_);send(w.d,server_);last_send_=clock_;}
  if(clock_>8){offline(sim);status_="HOST NOT FOUND";}
 }else if(mode_==Mode::Client){
  Controls local_in=input;
  if(!started_){auto paint=local_in.paint;auto cm=local_in.car_model;local_in={};local_in.paint=paint;local_in.car_model=cm;}
  sim.tick_local_mp(player_id_,local_in,dt,false);
  smooth_remote_players(sim,dt);
  if(clock_-last_send_>=sync_interval||input.reset){send_client_state(sim);last_send_=clock_;}
  if(clock_-last_receive_>5.0){offline(sim);status_="CONNECTION LOST";}
 }
}

std::string Network::local_ip(){
 ifaddrs* list=nullptr;if(getifaddrs(&list)!=0)return"0.0.0.0";std::string result="0.0.0.0";int best=-1;
 for(auto*p=list;p;p=p->ifa_next)if(p->ifa_addr&&p->ifa_addr->sa_family==AF_INET){auto*a=reinterpret_cast<sockaddr_in*>(p->ifa_addr);uint32_t host=ntohl(a->sin_addr.s_addr);if((host>>24)==127||host==0)continue;
  std::string name=p->ifa_name?p->ifa_name:"";bool private_ip=(host>>24)==10||(host>>16)==0xc0a8||(host>>20)==0xac1;int rank=private_ip?1:0;
  if(name.find("wlan")!=std::string::npos||name.find("wifi")!=std::string::npos||name.rfind("ap",0)==0)rank=4;else if(name.rfind("eth",0)==0)rank=2;
  if(rank>best){char text[INET_ADDRSTRLEN]{};inet_ntop(AF_INET,&a->sin_addr,text,sizeof(text));result=text;best=rank;}
 }
 freeifaddrs(list);return result;
}
}
