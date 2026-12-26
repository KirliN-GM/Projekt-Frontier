#pragma once

#include <cmath>

namespace FrontierAbility
{
    inline bool Living(float Life,float Maximum)
    {
        return Life>0.f && Life<=Maximum && std::isfinite(Maximum);
    }

    template<typename TClass,typename TBody>
    bool Valid(int Role,const TClass& Kit,const TBody& Body)
    {
        return Role>=0 && Role<6 && Kit.Id==Role && Living(Body.Life,Kit.HP) &&
            Kit.Duration>0.f && std::isfinite(Kit.Duration) &&
            Kit.Cooldown>0.f && std::isfinite(Kit.Cooldown) &&
            Body.PowerLeft>=0.f && Body.PowerLeft<=Kit.Duration &&
            Body.PowerCooldown>=0.f && Body.PowerCooldown<=Kit.Cooldown;
    }

    // Both clocks use the same simulation interval, including the cast frame.
    // Allow sub-millisecond roundoff after repeated float ticks at 30-120 Hz.
    inline float Elapse(float Remaining,float Seconds)
    {
        const float Next=Remaining-Seconds;
        return Next>.001f ? Next : 0.f;
    }
}
