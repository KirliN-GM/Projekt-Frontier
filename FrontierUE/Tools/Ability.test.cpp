#include "../Source/Frontier/FrontierAbility.h"
#include "../Source/Frontier/FrontierBalance.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>

namespace
{
    struct FKit { int Id; float Duration, Cooldown, HP; };
    struct FBody { float Life=10.f, PowerLeft=0.f, PowerCooldown=0.f; };
}

int main()
{
    using namespace FrontierAbility;
    constexpr FKit Classes[]={{0,5,20,90},{1,6,24,120},{2,8,26,100},
        {3,10,30,140},{4,6,18,160},{5,6,24,148}};
    constexpr auto Nan=std::numeric_limits<float>::quiet_NaN(),Inf=std::numeric_limits<float>::infinity();
    int Cases=0;
    for (const auto& K:Classes)
    {
        assert(Valid(K.Id,K,FBody{}));
        assert(!Valid((K.Id+1)%6,K,FBody{}));
        assert(!Valid(K.Id,K,FBody{0.f}) && !Valid(K.Id,K,FBody{K.HP+1.f}));
        assert(!Valid(K.Id,K,FBody{10.f,K.Duration+.01f,K.Cooldown}));
        assert(!Valid(K.Id,K,FBody{10.f,0.f,K.Cooldown+.01f}));
        for (auto Bad:{-1.f,Nan,Inf})
        {
            assert(!Valid(K.Id,K,FBody{Bad}));
            assert(!Valid(K.Id,K,FBody{10.f,Bad,0.f}));
            assert(!Valid(K.Id,K,FBody{10.f,0.f,Bad}));
            assert(!Valid(K.Id,FKit{K.Id,Bad,K.Cooldown,K.HP},FBody{}));
            assert(!Valid(K.Id,FKit{K.Id,K.Duration,Bad,K.HP},FBody{}));
            assert(!Valid(K.Id,FKit{K.Id,K.Duration,K.Cooldown,Bad},FBody{}));
        }
        for (int Hz:{15,24,30,45,60,90,120,144})
        {
            const float Dt=1.f/Hz;
            FBody State{10.f,K.Duration,K.Cooldown};
            float AllyLife=15.f;
            for (int N=0;N<int(K.Cooldown)*Hz;++N)
            {
                assert(Valid(K.Id,K,State) && State.PowerCooldown>0.f);
                assert((State.PowerLeft>0.f)==(N<int(K.Duration)*Hz));
                const float Pulse=Dt<State.PowerLeft?Dt:State.PowerLeft;
                if (K.Id==2)
                {
                    State.Life=FrontierBalance::Heal(State.Life,K.HP,Pulse);
                    AllyLife=FrontierBalance::Heal(AllyLife,160.f,Pulse);
                }
                State.PowerLeft=Elapse(State.PowerLeft,Dt);
                State.PowerCooldown=Elapse(State.PowerCooldown,Dt);
            }
            assert(State.PowerCooldown==0.f && State.PowerLeft==0.f);
            if (K.Id==2)
            {
                assert(std::abs(State.Life-34.f)<.002f);
                assert(std::abs(AllyLife-53.4f)<.002f);
            }
            ++Cases;
        }
    }
    std::printf("PASS class and clock validation, %d duration/cooldown cases, Medic and ally healing\n",Cases);
}
