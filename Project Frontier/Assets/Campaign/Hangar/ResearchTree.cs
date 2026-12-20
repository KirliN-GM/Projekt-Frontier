namespace Frontier.Campaign
{
using UnityEngine;
using P=PilotTalents;

// Each class has its own six permanent research ranks in the shared base save.
// A refunded talent temporarily suspends the corresponding research bonus.
// The saved research is never spent, refunded, or moved to another class.
internal static class ResearchTree
{
    internal static int Lab(BaseStock stock) =>
        stock?.settlement==null ? 0 : Outpost.Level(stock,Facility.Technology);

    // Independent gates for the three columns of each branch.
    internal static int MinimumLab(int slot,int rank) =>
        ((slot%3) switch { 0=>1,1=>4,_=>8 })+6*(rank-1);
    internal static int Cost(int slot,int rank) => 3+3*(slot%3)+4*rank*rank;
    internal static int Step(P.Effect effect) => effect switch {
        P.Effect.Health=>3, P.Effect.Speed or P.Effect.Damage=>2,
        P.Effect.Rush=>5, _=>1
    };

    internal static int Read(BaseStock stock,FrontierRole role)
    {
        var ranks=stock?.settlement?.research;
        int id=(int)role;
        if(ranks==null || (uint)id>=ranks.Length || (uint)id>=PlayerProgression.ClassCount)return 0;
        int raw=ranks[id];
        if((uint)raw>=(1u<<(2*P.Slots)))return 0;
        // A missing lab or an invalid legacy rank must not activate a bonus.
        int lab=Lab(stock), result=0;
        for(int i=0;i<P.Slots;i++)
        {
            int rank=P.Rank(raw,i);
            while(rank>0 && MinimumLab(i,rank)>lab)rank--;
            if(i%3!=0 && P.Rank(result,i-1)<2)
                rank=Mathf.Min(rank,P.Rank(result,i-1));
            result|=rank<<(2*i);
        }
        return result;
    }

    internal enum Gate { Ready, Maximum, Lab, Talent, Previous, Materials }
    internal static Gate Check(int lab,int materials,int build,int studied,int slot)
    {
        int next=P.Rank(studied,slot)+1;
        if(next>P.Ranks)return Gate.Maximum;
        if(lab<MinimumLab(slot,next))return Gate.Lab;
        if(P.Rank(build,slot)<next)return Gate.Talent;
        if(slot%3>0 && P.Rank(studied,slot-1)<Mathf.Min(next,2))return Gate.Previous;
        return materials<Cost(slot,next)?Gate.Materials:Gate.Ready;
    }

    // The rank displayed when the button was drawn is checked again for
    // double taps. The caller commits stock and project in one SaveOutfit.
    internal static bool Buy(BaseStock stock,FrontierRole role,int slot,int build,int expectedRank)
    {
        if(stock?.settlement==null || (uint)slot>=P.Slots ||
            (uint)role>=PlayerProgression.ClassCount)return false;
        int prior=Read(stock,role);
        if(P.Rank(prior,slot)!=expectedRank ||
           Check(Lab(stock),stock.TotalMaterials,build,prior,slot)!=Gate.Ready)return false;
        if(!Outpost.Spend(stock,Cost(slot,expectedRank+1)))return false;
        var colony=stock.settlement;
        if(colony.research?.Length!=PlayerProgression.ClassCount)
            System.Array.Resize(ref colony.research,PlayerProgression.ClassCount);
        colony.research[(int)role]=prior+(1<<(2*slot));
        return true;
    }
}
}
