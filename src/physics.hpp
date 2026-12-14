#pragma once
#include "core.hpp"
#include <memory>
namespace extreme {
class VehiclePhysics {
 struct Impl;std::unique_ptr<Impl> impl_;
 public:
 VehiclePhysics(const Scene&,std::array<Car,max_cars>&);
 ~VehiclePhysics();
 void control(int,const original::Drive&,const Controls&,float);
 void step(float,int local_only_player=-1);
 void teleport(int);
};
}
