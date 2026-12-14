#pragma once
namespace extreme {
// A ready sensor FD stays ready until it is read. Dispatch each result BEFORE
// polling again; cap the batch so continuous input cannot starve simulation.
template<class Poll,class Dispatch,class Stop>
int pump_events(Poll poll,Dispatch dispatch,Stop stop,int budget=64){
 int count=0;
 while(count<budget&&!stop()){
  int id=poll(count==0);if(id<0)break;
  dispatch(id);++count;
 }
 return count;
}
}
