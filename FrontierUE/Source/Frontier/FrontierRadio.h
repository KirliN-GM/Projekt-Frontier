#pragma once

// No world, mixer or language dependencies. The clock follows live mission time.
namespace FrontierStory
{
    // The first six entries address the original RadioEN bank.
    enum ELine { None, Signal, Answer, Request, Receipt, Boss, Clear,
        FieldReport, FieldResponse, PhaseReport, PhaseResponse };

    struct FRadioFrame
    {
        bool Arena=false, Dead=false;
        int Phase=1;
        bool ObjectiveDone=false, SideDone=false, HasRequest=false, Replies=true;
    };

    struct FCadence
    {
        // Between unrelated exchanges leave room for combat sounds. A direct
        // answer belongs to its call, not to the start of the next exchange.
        static constexpr float Quiet=3.f;
        static constexpr float Freshness=3.5f;
        float Rest=0.f;
        int Latest=None;
        float Expires=0.f;

        void Reserve(float Duration)
        {
            if(Rest<Duration+Quiet) Rest=Duration+Quiet;
        }

        void Discard()
        {
            Latest=None;
            Expires=0.f;
        }

        int Advance(const FRadioFrame& Now,float Dt,int Previous,int& Heard,float& Remaining)
        {
            const auto Seen=[&](int Id) { return (Heard & (1<<Id))!=0; };
            const auto Take=[&](int Id)
            {
                Heard|=1<<Id;
                Discard();
                return Id;
            };
            const bool Ending=Remaining>0.f && Remaining<=Dt;
            Remaining=Remaining>Dt?Remaining-Dt:0.f;
            Rest=Rest>Dt?Rest-Dt:0.f;
            if(Ending) Reserve(0.f);
            if(Latest!=None && (Expires-=Dt)<=0.f) Discard();

            // A boss or extraction may interrupt any call or answer.
            if(Now.Dead) return Seen(Clear)?None:Take(Clear);
            if(Now.Arena && !Seen(Boss)) return Take(Boss);

            // Consume milestones as they happen, even on a busy or muted
            // channel. Preserve only the newest one for a short grace period.
            const auto Mark=[&](int Id,bool Enabled)
            {
                if(Seen(Id)) return;
                Heard|=1<<Id;
                if(Enabled){Latest=Id; Expires=Freshness;}
            };
            if(Now.Arena)
            {
                if(Now.Phase>=2) Mark(PhaseReport,Now.Replies && Now.Phase==2);
                if(Now.Phase!=2 && Latest==PhaseReport) Discard();
            }
            else
            {
                if(Now.SideDone) Mark(Receipt,true);
                if(Now.ObjectiveDone) Mark(FieldReport,Now.Replies);
            }
            if(!Now.Replies && (Latest==FieldReport || Latest==PhaseReport)) Discard();
            if(Remaining>0.f) return None;
            if(Latest!=None) return Rest>0.f?None:Take(Latest);

            // A direct response may start only at the end of its own call.
            // Older opening lines may never run after advancing the mission.
            if(Ending && Now.Replies)
            {
                if(!Now.Arena && Previous==FieldReport && !Seen(FieldResponse)) return Take(FieldResponse);
                if(Now.Arena && Now.Phase==2 && Previous==PhaseReport && !Seen(PhaseResponse)) return Take(PhaseResponse);
            }
            if(Now.Arena || Now.SideDone || Now.ObjectiveDone || Seen(Receipt) || Seen(FieldReport)) return None;
            if(Ending && Previous==Signal && !Seen(Answer)) return Take(Answer);
            if(Rest>0.f) return None;
            if(!Seen(Signal)) return Take(Signal);
            if(Previous==Answer && Now.HasRequest && !Seen(Request)) return Take(Request);
            return None;
        }
    };
}
