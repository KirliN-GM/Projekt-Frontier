#include "../Source/Frontier/FrontierRadio.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

// This test uses the same state machine as AFrontierPilot::UpdateRadio.
// Simulated clocks include ordinary and slow frame rates. No audio device.
int main()
{
    using namespace FrontierStory;
    int trials=0;
    for (int hz:{10,15,24,30,45,60,90,120,144})
    for (int order=0;order<3;++order)
    for (bool crew:{false,true})
    for (bool request:{false,true})
    {
        const float delta=1.f/hz;
        FCadence clock;
        FRadioFrame state;
        state.HasRequest=request;
        state.Replies=crew;
        int heard=0,previous=None;
        float duration=0;
        auto step=[&]()
        {
            const int next=clock.Advance(state,delta,previous,heard,duration);
            if(next!=None) previous=next;
            return next;
        };
        assert(step()==Signal);
        duration=5.25f;
        // Two milestones during the opening line, in either order or at once.
        // Neither one should play after its context has expired.
        state.SideDone=order!=1;
        state.ObjectiveDone=order!=0;
        assert(step()==None);
        state.SideDone=state.ObjectiveDone=true;
        for(int i=0;i<45*hz;++i)assert(step()==None);
        assert(clock.Latest==None);
        state.Replies=true;
        for(int i=0;i<10*hz;++i)assert(step()==None);

        // The boss and the end of the mission always take priority, even
        // during an interruption. A fast transition to phase 3 drops phase 2.
        clock.Reserve(2.f);
        duration=3.f;
        state.Arena=true;
        assert(step()==Boss);
        duration=3.8f;
        state.Phase=2;
        assert(step()==None);
        state.Phase=3;
        for(int i=0;i<12*hz;++i)assert(step()==None);
        state.Dead=true;
        clock.Reserve(3.f);
        assert(step()==Clear);
        for(int i=0;i<10*hz;++i)assert(step()==None);

        // A timely objective can still have exactly one relevant reply.
        clock={};
        heard=(1<<Signal)|(1<<Answer);
        previous=Answer;
        state={};
        state.ObjectiveDone=true;
        state.HasRequest=request;
        clock.Reserve(0.f);
        for(int i=1;i<3*hz;++i)assert(step()==None);
        if(step()==None)assert(step()==FieldReport);
        assert(previous==FieldReport);
        duration=4.2f;
        int replies=0;
        for(int i=0;i<20*hz;++i)
        {
            const int next=step();
            if(next==FieldResponse){++replies;duration=2.4f;}
            else assert(next==None);
        }
        assert(replies==1);
        ++trials;
    }
    std::printf("PASS %d radio scenarios, 10-144 Hz\n",trials);
}
