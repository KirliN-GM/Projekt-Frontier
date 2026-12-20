namespace Frontier.Campaign
{
using UnityEngine;

// One preference per species, independent of language and class. Zero means
// unknown. A positive entry stores the number of defeats plus one for discovery.
internal static class BestiaryLog
{
    const string Key = "Frontier_Bestiary_v1_";
    static int[] records;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Clear() => records=null;

    internal static int Read(int id)
    {
        if(records==null)
        {
            records=new int[FoeCatalog.Units.Length];
            for(int i=0;i<records.Length;i++)
                records[i]=Mathf.Max(0,PlayerPrefs.GetInt(Key+i,0));
        }
        return records[id];
    }

    static int Next(int before,bool defeat) =>
        defeat && before<int.MaxValue ? Mathf.Max(1,before)+1 : Mathf.Max(1,before);

    internal static void Spot(FoeAgent agent) => Observe(agent,false);
    internal static void Record(FoeAgent agent) => Observe(agent,true);

    static void Observe(FoeAgent agent,bool defeat)
    {
        if(!agent || !agent.Campaign || (uint)agent.Id>=(uint)FoeCatalog.Units.Length)return;
        int id=agent.Id;
        int before=Read(id);
        if(!defeat && before>0)return;
        // A dummy created for an editor test has no career. Training targets
        // never contribute to a campaign record.
        if(!agent.Target || !agent.Target.TryGetComponent<PlayerProgression>(out _))return;
        int after=Next(before,defeat);
        if(before==after)return;
        records[id]=after;
        // Use the same flush as career and inventory, never a disk sync per shot.
        PlayerPrefs.SetInt(Key+id,after);
    }

#if UNITY_EDITOR
    internal static void Verify()
    {
        int spot=Next(0,false);
        if(spot!=1 || Next(spot,false)!=spot || Next(0,true)!=2 || Next(spot,true)!=2 ||
            Next(Next(spot,true),true)!=3 || Next(17,false)!=17 || Next(int.MaxValue,true)!=int.MaxValue)
            throw new System.InvalidOperationException("Frontier / Bestiary / counters");
    }
#endif
}
}
