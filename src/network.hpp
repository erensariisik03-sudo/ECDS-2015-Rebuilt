#pragma once
#include "core.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace extreme {
class Network {
 public:
 enum class Mode {Offline,Host,Connecting,Client};
 struct Address {uint32_t ip=0;uint16_t port=0;bool operator==(Address b)const{return ip==b.ip&&port==b.port;}};
 struct DiscoveredRoom {
  std::string ip;
  uint16_t port=45444;
  std::string name;
  uint8_t players=1;
  uint8_t max_players_count=max_players;
  bool started=false;
  uint8_t host_car_model=0;
  double last_seen=0;
 };
 struct ChatMessage {
  int sender_id=0;
  std::string text;
  double time=0;
 };
 private:
 struct Peer {bool used=false;Address address;uint64_t nonce=0,token=0;uint32_t sequence=0;double seen=0;};
 struct NetTarget {
  Vec3 pos{},vel{};
  float yaw=0,yaw_rate=0,speed=0,steering=0,steer_left=0,steer_right=0,distance=0;
  bool valid=false;
  float age=0;
  double last_rx_time=0;
 };
 bool started_=false,npc_seeded_=false;
 int socket_=-1,disc_socket_=-1;uint16_t host_port_=45444;
 Mode mode_=Mode::Offline;Address server_;std::array<Peer,max_players> peers_{};
 std::array<NetTarget,max_players> targets_{};
 std::vector<DiscoveredRoom> rooms_;
 std::vector<ChatMessage> chat_;
 uint32_t chat_seq_=0;
 double last_chat_time_=-100.0;
 uint64_t nonce_=0,token_=0;uint32_t sequence_=0,last_snapshot_=0;int player_id_=0;
 double clock_=0,rt_clock_=0,disc_clock_=0,last_send_=-1,last_rt_send_=-1,last_npc_send_=-10.0,last_receive_=0,last_beacon_=-10.0;
 std::string status_="OFFLINE";
 bool open(uint16_t port);bool open_discovery(bool bind_port);void close_discovery();
 void receive(Simulation&);
 void send_player_sync(const Simulation&);
 void send_client_state(const Simulation&);
 void send_npc_sync(const Simulation&,int only_peer=-1);
 void smooth_remote_players(Simulation&,float dt);
 void send(const std::vector<uint8_t>&,Address);
 void welcome(int id,const Simulation&);
 void broadcast_beacon(const Simulation&);
 void broadcast_chat(int sender_id,const std::string& text);
 void append_chat(int sender_id,const std::string& text);
 public:
 ~Network();void offline(Simulation&);bool host(Simulation&,uint16_t port=45444);
 bool join(Simulation&,const std::string& ip,uint16_t port=45444);
 void tick(Simulation&,Controls,float dt);
 void pump_realtime(Simulation&,float dt);
 void poll_discovery(float dt);
 void send_chat(const std::string& text);
 Mode mode()const{return mode_;}int player_id()const{return player_id_;}
 void start_session(){if(mode_==Mode::Host)started_=true;}bool session_started()const{return started_;}
 const std::string& status()const{return status_;}
 const std::vector<DiscoveredRoom>& discovered_rooms()const{return rooms_;}
 const std::vector<ChatMessage>& chat_messages()const{return chat_;}
 uint32_t chat_seq()const{return chat_seq_;}
 double chat_age()const{return clock_-last_chat_time_;}
 static std::string local_ip();
 static constexpr uint16_t discovery_port=45445;
 static constexpr double sync_interval=1.0/120.0;
};
}
