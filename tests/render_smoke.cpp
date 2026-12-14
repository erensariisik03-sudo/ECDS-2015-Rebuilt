// Run the actual C++ mobile renderer on a desktop EGL ES3 pbuffer.
#include "core.hpp"
#include "network.hpp"
#include "renderer.hpp"
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <chrono>
#include <unistd.h>

using namespace extreme;
int main(int argc,char**argv){try{
 if(argc<3)throw std::runtime_error("Usage: render_smoke ASSET_DIRECTORY OUTPUT.ppm");
 std::string root=argv[1];ReadFile read=[&](const std::string&n){std::ifstream f(root+"/"+n,std::ios::binary);if(!f)throw std::runtime_error("Missing "+n);return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)),{});};
 auto scene=Scene::load(read("world.bin"));Simulation sim(scene);Network network;
 EGLDisplay display=eglGetPlatformDisplay(0x31DD,nullptr,nullptr);if(display==EGL_NO_DISPLAY||!eglInitialize(display,nullptr,nullptr))throw std::runtime_error("EGL initialization failed");eglBindAPI(EGL_OPENGL_ES_API);
 EGLint config_attrs[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT_KHR,EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_DEPTH_SIZE,24,EGL_NONE};EGLConfig config;EGLint count=0;
 if(!eglChooseConfig(display,config_attrs,&config,1,&count)||!count)throw std::runtime_error("ES3 config missing");
 EGLint context_attrs[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};EGLContext context=eglCreateContext(display,config,EGL_NO_CONTEXT,context_attrs);
 constexpr int w=1280,h=720;EGLint surface_attrs[]={EGL_WIDTH,w,EGL_HEIGHT,h,EGL_NONE};EGLSurface surface=eglCreatePbufferSurface(display,config,surface_attrs);
 if(!eglMakeCurrent(display,surface,surface,context))throw std::runtime_error("ES3 context failed");
 if(argc>3)sim.move_to_zone(0,std::stoi(argv[3]));
 // Optional world position/yaw lets a regression capture revisit a reported road.
 if(argc>11){auto&c=sim.cars[0];c.position={std::stof(argv[8]),std::stof(argv[9]),std::stof(argv[10])};c.yaw=std::stof(argv[11]);c.rotation={0,std::sin(-c.yaw/2),0,std::cos(-c.yaw/2)};}
 Renderer renderer;renderer.initialize(scene,read);renderer.resize(w,h);renderer.menu=Driving;renderer.playing=true;if(argc>6){renderer.menu=std::stoi(argv[6]);renderer.playing=renderer.menu==Driving||renderer.menu==Pause;}if(argc>4)renderer.control_mode=std::stoi(argv[4]);if(argc>5)renderer.camera_mode=std::stoi(argv[5]);
 Network other;Simulation client(scene);
 if(renderer.menu==Lan){uint16_t port=uint16_t(48500+getpid()%500);if(!network.host(sim,port)||!other.join(client,"127.0.0.1",port))throw std::runtime_error("Preview room connection failed");renderer.network_role=int(Network::Mode::Host);}
 for(int warmup=0;warmup<150;warmup++){if(renderer.menu==Lan)other.tick(client,{},.02f);network.tick(sim,{},.02f);}
 if(renderer.menu==Lan&&other.mode()!=Network::Mode::Client)throw std::runtime_error("Preview room client not connected");
 TouchInput touch;if(argc>7&&std::string(argv[7])=="gas"){
  auto buttons=renderer.buttons(false);for(auto&b:buttons)if(b.action==13){touch.down(0,b.rect.x+b.rect.w/2,b.rect.y+b.rect.h/2,buttons);break;}renderer.pressed=touch.pressed();
 }
 auto start=std::chrono::steady_clock::now();
 for(int i=0;i<60;i++){if(renderer.menu==Lan)other.tick(client,{},.02f);network.tick(sim,touch.controls(renderer),.02f);float seconds=std::chrono::duration<float>(std::chrono::steady_clock::now()-start).count();renderer.render(sim,network,1.f/60,false,"192.168.1.100",0,i/std::max(.001f,seconds));}
 glFinish();auto err=glGetError();if(err!=GL_NO_ERROR)throw std::runtime_error("GL error "+std::to_string(err));
 std::vector<unsigned char> pixels(w*h*4);glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());std::ofstream out(argv[2],std::ios::binary);out<<"P6\n"<<w<<" "<<h<<"\n255\n";for(int y=h-1;y>=0;y--)for(int x=0;x<w;x++)out.write(reinterpret_cast<char*>(pixels.data()+(y*w+x)*4),3);
 std::cout<<"Renderer: "<<glGetString(GL_RENDERER)<<"\nGL error: 0\nOriginal world assets, car and native HUD rendered on desktop GLES; no Android device test.\n";
 renderer.shutdown();eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);eglDestroySurface(display,surface);eglDestroyContext(display,context);eglTerminate(display);return 0;
 }catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}}
