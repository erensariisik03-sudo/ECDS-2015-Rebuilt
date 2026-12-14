#include "core.hpp"
#include <iostream>
#include <stdexcept>
using namespace extreme;
static int checks=0;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);checks++;}
static bool near(float a,float b,float tolerance=1e-5f){return std::abs(a-b)<tolerance;}
int main(){try{
 using namespace original;
 Ramp ramp;check(near(ramp.update(true,0),.075f),"First gas edge adds 0.075 immediately");
 check(near(ramp.update(true,.099f),.075f),"No early repetition");check(near(ramp.update(true,.001f),.15f),"0.1 second repeat");
 for(int i=0;i<12;i++)ramp.update(true,.1f);check(near(ramp.value,1),"Gas saturates at 1");
 check(near(ramp.update(false,0),.925f),"Release decrements immediately");for(int i=0;i<13;i++)ramp.update(false,.1f);check(near(ramp.value,0),"Release reaches zero");
 Ramp at50,at100;for(int i=0;i<50;i++)at50.update(true,.02f);for(int i=0;i<100;i++)at100.update(true,.01f);check(near(at50.value,at100.value),"Input ramp is independent of sampling step");
 Ramp hand;check(near(hand.update(true,0,.085f),.085f),"Original handbrake step is 0.085");
 InputState input;auto d=send_input(input,0,0,0,0,0,0,0);check(d.gear==0&&input.brake_release,"Idle selects neutral and arms reverse");
 d=send_input(input,1,0,0,0,0,0,0);check(d.gear==1&&d.motor==1,"Gas selects forward from neutral");
 d=send_input(input,0,1,0,0,5,0,0);check(d.gear==1&&d.motor==0&&d.brake==1&&!input.brake_release,"Moving brake stays in forward");
 d=send_input(input,0,1,0,0,0,0,0);check(d.gear==1&&d.brake==1,"Holding brake after stopping cannot select reverse");
 send_input(input,0,0,0,0,0,0,0);d=send_input(input,0,1,0,0,0,0,0);check(d.gear==-1&&d.motor==1&&d.brake==0,"Release then brake selects reverse");
 d=send_input(input,1,0,0,0,-3,0,0);check(d.gear==-1&&d.brake==1&&d.motor==0,"Gas brakes while reversing");
 check(displayed_speed(10)==72&&displayed_speed(-10)==72,"Original HUD doubles physical speed and uses absolute value");
 check(near(friction_value(forward_coeffs,50,2),1.122f),"Original friction table first boundary");
 check(near(friction_value(forward_coeffs,75,1),.8375f),"Original friction table interpolation");
 check(near(forward_max_slip(),2.7040963f,1e-4f),"Serialized Coche1 forward slip scale retained");
 auto right=steer_angles(1,0,false),left=steer_angles(-1,0,false);check(near(right[1],pi/4)&&right[0]<right[1],"Ackermann inside/outside right angles");
 check(near(left[0],-right[1])&&near(left[1],-right[0]),"Ackermann left/right symmetry");
 auto fast=steer_angles(1,30,true);check(fast[1]<right[1]&&fast[0]<fast[1],"ESP narrows high speed steering");
 auto motor=traction(15,0,0,1,0,true,true),unlimited=traction(15,0,0,1,0,false,true);check(near(motor.motor,forward_peak_slip())&&near(unlimited.motor,15),"TC caps motor command at original peak slip");
 auto abs_on=traction(0,2.7f,0,1,0,true,true),abs_off=traction(0,2.7f,0,1,0,true,false);check(near(abs_on.brake,forward_peak_slip())&&near(abs_off.brake,2.7f),"ABS limits brake slip");
 auto handbrake=traction(0,0,1,1,0,true,true);check(near(handbrake.brake,forward_max_slip()),"Handbrake uses rear maximum slip");
 auto rolling=traction(0,0,0,0,10,true,true);check(near(rolling.brake,rollingFrictionSlip/brakeForceFactor),"Original rolling friction command");
 check(near(drag_force(10),-1032.f,.01f)&&near(drag_force(-10),1032.f,.01f),"Original aerodynamic force and sign");
 EngineState engine;engine.update(0,1);check(near(engine.rpm,2000)&&engine.gear==0,"Original idle RPM");
 engine.update(10/original::wheel_radius,1);check(engine.gear==1&&engine.rpm>2000,"Original first gear RPM mapping");engine.update(20/original::wheel_radius,1);check(engine.gear==2,"Original six speed upshift thresholds");engine.update(-10/original::wheel_radius,1);check(engine.gear==-1&&engine.pitch()>.25f,"Original reverse engine RPM and pitch");
 SteeringWheel wheel;wheel.press(0,-100);wheel.drag(100,0);check(near(wheel.angle,-90)&&near(wheel.value(),90/140.f),"Original wheel gesture and serialized 140 degree range");
 wheel.drag(.01f,100);check(near(wheel.angle,-140)&&near(wheel.value(),1),"Wheel clamps at serialized max");
 wheel.release();wheel.update(.1f);check(near(wheel.angle,-40),"Wheel returns 1000 degrees per second");wheel.update(.1f);check(near(wheel.value(),0),"Wheel return does not overshoot");
 std::cout<<"PASS "<<checks<<" original control checks (does not validate PhysX equivalence)\n";return 0;
 }catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}}
