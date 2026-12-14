#pragma once
#include "original_tuning.hpp"
#include <algorithm>
#include <array>
#include <cmath>

// Source: recovered GameLogic, CarMain, CarControl, CarWheelFriction.
// These are the original control equations, NOT a replacement for PhysX WheelCollider.
namespace extreme::original {
inline float limit(float x,float a,float b){return std::max(a,std::min(b,x));}
inline float inverse(float a,float b,float v){return a==b?0:limit((v-a)/(b-a),0,1);}
struct Ramp {
 float value=0,clock=0;bool held=false;
 float update(bool pressed,float dt,float step=.075f){
  // InvokeRepeating starts immediately on an edge, then every 0.1 s.
  if(held!=pressed){held=pressed;clock=0;value=limit(value+(held?step:-step),0,1);}
  clock+=dt;
  while(clock>=.1f-1e-6f){clock-=.1f;value=limit(value+(held?step:-step),0,1);}
  return value;
 }
};
struct InputState {Ramp gas,brake,left,right,hand;bool brake_release=false;int gear=1;};
struct Drive {float motor=0,brake=0,steer=0,hand=0;int gear=0;};
inline Drive send_input(InputState& state,float gas,float brake,float steer,float hand,float speed,float sideways,float yaw_rate){
 float speed2=speed*speed;
 if(speed2<.2f&&gas==0&&brake==0){state.brake_release=true;state.gear=0;}
 if(state.brake_release){
  if(speed2<.2f){if(brake>0)state.gear=-1;if(gas>0)state.gear=1;}
  else if(sideways*sideways<.2f&&std::abs(yaw_rate)<.2f){
   if(speed>0&&state.gear<=0&&(gas>0||brake>0))state.gear=1;
   if(speed<0&&state.gear>=0&&(gas>0||brake>0))state.gear=-1;
  }
 }
 Drive d;d.gear=state.gear;d.steer=steer;d.hand=hand;
 if(d.gear<0){d.motor=brake;d.brake=gas;}else{d.motor=gas;d.brake=brake;}
 if(d.brake>0)state.brake_release=false;
 return d;
}
inline constexpr float forward_coeffs[]={.561f,1.114f,1.659f,2.195f,2.724f,3.246f,3.759f,4.266f,4.765f,5.257f,5.741f,6.219f,6.69f,7.154f,7.611f,8.062f,8.506f,8.944f,9.376f,9.801f,10.223f,10.636f,11.044f,11.443f,11.839f,12.229f,12.614f,12.99f,13.363f,13.731f,14.095f,14.452f,14.805f,15.153f,15.496f,15.834f,16.167f,16.495f,16.819f,17.138f,17.453f,17.772f,18.078f,18.38f,18.667f,18.97f,19.26f,19.545f,19.826f,20.103f};
inline constexpr float sideways_coeffs[]={.555f,1.095f,1.622f,2.135f,2.636f,3.124f,3.6f,4.06f,4.513f,4.951f,5.382f,5.793f,6.199f,6.602f,7.002f,7.348f,7.723f,8.096f,8.419f,8.782f,9.101f,9.403f,9.779f,10.026f,10.322f,10.695f,10.921f,11.157f,11.465f,11.807f,12.005f,12.202f,12.44f,12.741f,13.06f,13.234f,13.394f,13.57f,13.78f,14.033f,14.333f,14.567f,14.707f,14.835f,14.969f,15.119f,15.291f,15.489f,15.714f,15.966f};
inline float friction_value(const float* coefficients,float slope,float slip){
 float n;if(slope<=50)n=coefficients[0]*slope/50;
 else if(slope>=2500)n=coefficients[49];
 else{int idx=int(slope/50);n=coefficients[idx-1]+(coefficients[idx]-coefficients[idx-1])*(slope-idx*50)/50;}
 return n*slip;
}
inline std::array<float,2> peak(const float* coeff,const float* curve){
 float x0=1,x1=1+curve[1],y0=friction_value(coeff,curve[0],x0),y1=friction_value(coeff,curve[2],x1);
 float dx=x1-x0,f=(1+dx/(dx+1))*.9f;std::array<float,2> best{0,-INFINITY};int n=std::max(10,int(dx*10));
 for(int i=0;i<=n;i++){float t=float(i)/n,t2=t*t,t3=t2*t,a=2*t3-3*t2+1,b=-2*t3+3*t2,c=t3-2*t2+t,d=t3-t2;
  std::array<float,2> p{a*x0+b*x1+c*dx*f+d*dx*1.3f,a*y0+b*y1+c*(y0*x1-y0)*f};
  if(p[1]>=best[1])best=p;else break;
 }return best;
}
inline float forward_peak_slip(){static auto p=peak(forward_coeffs,forward_curve);return motorPerformancePeak/p[1]*p[0];}
inline float forward_max_slip(){static auto p=peak(forward_coeffs,forward_curve);return motorPerformancePeak/p[1]*(1+forward_curve[1]);}
inline std::array<float,2> steer_angles(float input,float speed,bool esp){
 constexpr float rad=.0174532925199433f;float maximum=steerMax;static auto p=peak(sideways_coeffs,sideways_curve);
 // CarSettings serializes espLevel=0.5 for the original Coche1.
 float v=std::abs(speed*.5f);if(esp&&v>p[0])maximum=std::asin(p[0]/v)/rad;
 float left=0,right=0;
 if(input>0){right=std::min(steerMax*input,maximum);left=std::atan(1/(std::tan((90-right)*rad)+track/wheelbase))/rad;}
 else if(input<0){left=std::max(steerMax*input,-maximum);right=-std::atan(1/(std::tan((90+left)*rad)+track/wheelbase))/rad;}
 return{left*rad,right*rad};
}
struct Traction {float motor=0,brake=0;};
inline Traction traction(float motor_slip,float brake_slip,float hand,float motor_input,float speed,bool tc,bool abs,bool grounded=true){
 float peak_slip=forward_peak_slip(),maximum=forward_max_slip(),num=std::abs(motor_slip),command;
 if(grounded){float v=std::abs(speed);
  if(v+peak_slip<=motorMax){command=std::max(0.f,num-v);if(tc)command=std::min(command,peak_slip);}
  else command=peak_slip*num/motorMax; // Serialized tractionV3 is false for Coche1.
  if(motor_slip<0)command=-command;
 }else command=motor_slip;
 if(abs)brake_slip=std::min(brake_slip,peak_slip);
 brake_slip=std::max(brake_slip,hand*maximum);
 if(motor_input==0)brake_slip+=rollingFrictionSlip/brakeForceFactor;
 if(speed*speed>maxSpeed*maxSpeed)command=0;
 return{command,brake_slip};
}
inline float drag_force(float speed){float factor=.5f*airDrag*1.29f;return -factor*speed*std::abs(speed)-frictionDrag*factor*speed;}
inline int displayed_speed(float signed_speed){return int(std::abs(signed_speed*3.6f*2));}
struct EngineState {
 int gear=0,last_gear=0;float rpm=0,damping=engineGearUpSpeed;
 void update(float wheel_spin_radians,float dt,float top_mult=1.0f){
  // Scale transmission ratio per car so gear 6 hits exact redline (engineMaxRPM) at that car's authentic top speed!
  float eff_ratio=transmissionRatio;
  if(top_mult>0.01f&&std::abs(top_mult-1.0f)>1e-4f){
   float max_trans=(engineGearUpRPM-engineIdleRPM)+(gearCount-2.f)*(engineGearUpRPM-engineGearDownRPM)+(engineMaxRPM-engineGearDownRPM);
   float top_wrad=(maxSpeed*top_mult)/wheel_radius;
   eff_ratio=max_trans/std::max(1.f,top_wrad*57.29578f/6.f);
  }
  float transmission=wheel_spin_radians*57.29578f/6*eff_ratio,value=0;
  if(std::abs(wheel_spin_radians)<1){gear=0;value=engineIdleRPM+std::abs(transmission);}
  else if(transmission>=0){float start=engineGearUpRPM-engineIdleRPM;
   if(transmission<start){gear=1;value=transmission+engineIdleRPM;}
   else{float step=engineGearUpRPM-engineGearDownRPM;gear=2+int((transmission-start)/step);
    if(gear>int(gearCount)){gear=int(gearCount);value=transmission-start-(gearCount-2)*step+engineGearDownRPM;}
    else value=std::fmod(transmission-start,step)+engineGearDownRPM;
   }
  }else{gear=-1;value=std::abs(transmission)+engineIdleRPM;}
  value=limit(value,10,engineMaxRPM);
  if(gear!=last_gear){damping=gear<=last_gear?engineGearDownSpeed:engineGearUpSpeed;last_gear=gear;}
  rpm+=(value-rpm)*limit(damping*dt,0,1);
 }
 float pitch()const{float t=inverse(engineIdleRPM,engineMaxRPM,rpm);return engineAudioIdlePitch+(engineAudioMaxPitch-engineAudioIdlePitch)*t;}
 float volume()const{float t=inverse(engineIdleRPM,engineMaxRPM,rpm);return engineAudioIdleVolume+(engineAudioMaxVolume-engineAudioIdleVolume)*t;}
};
// Stateful pointer capture, Unity's Vector2.Angle convention converted to screen Y-down.
struct SteeringWheel {
 float angle=0,old_angle=0;bool pressed=false;
 static float touch_angle(float x,float y){return std::acos(limit(-y/std::max(.00001f,std::hypot(x,y)),-1,1))*57.2957795f;}
 void press(float x,float y){pressed=true;old_angle=touch_angle(x,y);}
 void drag(float x,float y){float a=touch_angle(x,y);if(std::hypot(x,y)>10)angle+=(x>0?-1:1)*(a-old_angle);angle=limit(angle,-wheel_angle_max,wheel_angle_max);old_angle=a;}
 void release(){pressed=false;}
 void update(float dt){if(!pressed){float step=wheel_return_speed*dt;angle=angle>0?std::max(0.f,angle-step):std::min(0.f,angle+step);}}
 float value()const{return -angle/wheel_angle_max;}
 void reset(){angle=old_angle=0;pressed=false;}
};
}
