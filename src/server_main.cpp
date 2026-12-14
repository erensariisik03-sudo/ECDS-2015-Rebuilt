#include "core.hpp"
#include "network.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <thread>

int main(int argc,char**argv){
 try{
  std::string file=argc>1?argv[1]:"assets/world.bin";std::ifstream f(file,std::ios::binary);if(!f)throw std::runtime_error("World file missing");std::vector<uint8_t>b((std::istreambuf_iterator<char>(f)),{});auto scene=extreme::Scene::load(b);extreme::Simulation sim(scene);extreme::Network net;uint16_t port=argc>2?uint16_t(std::stoi(argv[2])):45444;if(!net.host(sim,port))throw std::runtime_error("Host port unavailable");sim.cars[0].active=false;net.start_session();
  std::cout<<"LAN host "<<extreme::Network::local_ip()<<":"<<port<<" (3 remote slots)"<<std::endl;
  auto next=std::chrono::steady_clock::now();while(true){next+=std::chrono::microseconds(16667);net.tick(sim,{},1.f/60);std::this_thread::sleep_until(next);}
 }catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}
}
