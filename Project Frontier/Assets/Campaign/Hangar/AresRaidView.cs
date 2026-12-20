namespace Frontier.Campaign
{
using System;
using UnityEngine;

// The paid defense shares the actual Ares wall, turret sockets and camera with
// the construction view. Training uses a different, non-paying simulation.
public sealed partial class ColonyViewport
{
    AresRaid raid;
    Action refreshRaid;
    Action<int> discharge,retaliate;
    FoeRig[] attackers;
    Transform[] rays;
    Transform reticle,screen;
    float[] scorch,strike;
    AudioSource raidSound;
    AudioClip cannon,impactSound;
    float remainder,readClock;
    int salvo;
    static readonly Vector3 Across=new Vector3(1,0,-1).normalized;
    static Vector3 Rail(int lane)=>Across*(lane-1)*7.4f;

    internal void Defend(AresRaid battle,Action refresh)
    {
        if(!battery || battery.Count!=battle.Fort.Guns)
            throw new InvalidOperationException("ARES / wall does not match the deployed battery");
        raid=battle;
        refreshRaid=refresh;
        discharge=RaidShot;
        retaliate=RaiderShot;
        orbit.Place(Approach*33.5f,8.6f,45,46);
        attackers=new FoeRig[3];
        rays=new Transform[3];
        scorch=new float[3];
        strike=new float[3];
        var material=battery.GetComponentInChildren<MeshRenderer>().sharedMaterial;
        var line=new ColonyMesh(32);
        line.Box(Vector3.forward*.5f,new Vector3(.1f,.1f,1),new Color32(255,60,37,41));
        for(int i=0;i<3;i++)
        {
            var enemy=Child("Raid / assault "+i,scene).gameObject.AddComponent<FoeRig>();
            enemy.Build(i==0?24:i==1?19:22,i==1?1.52f:1.32f);
            enemy.transform.localRotation=Quaternion.LookRotation(-Approach);
            foreach(var t in enemy.GetComponentsInChildren<Transform>(true))t.gameObject.layer=Layer;
            attackers[i]=enemy;
            rays[i]=i==0?line.Bake(model,"Raid / enemy burst",material):Instantiate(rays[0],model,false);
            rays[i].gameObject.SetActive(false);
        }
        var mark=new ColonyMesh(120);
        var mint=new Color32(76,248,241,41);
        for(int i=0;i<4;i++)mark.Stripe(Vector3.zero,1.93f,2.1f,mint,90*i,90*i+65,8);
        reticle=mark.Bake(model,"Raid / target",material);
        var grid=new ColonyMesh(220);
        for(int i=0;i<5;i++)
        {
            var point=Approach*30.4f+Vector3.up*(.2f+.7f*i);
            grid.Beam(point-12*Across,point+12*Across,.07f,.07f,mint);
        }
        screen=grid.Bake(model,"Raid / barrier",material);
        raidSound=gameObject.AddComponent<AudioSource>();
        raidSound.playOnAwake=false;
        raidSound.ignoreListenerPause=true;
        raidSound.spatialBlend=0;
        cannon=Resources.Load<AudioClip>("FrontierAudio/Pulse");
        impactSound=Resources.Load<AudioClip>("FrontierAudio/ClawHit");
        Pose(0);
        Frame();
    }

#if UNITY_EDITOR
    internal void VerifyRaidScene()
    {
        var isolated=new BaseStock();
        Outpost.Ensure(isolated).levels=(int[])ranks.Clone();
        int calls=0;
        Defend(AresRaid.Begin(isolated),()=>calls++);
        int life=raid.Front[0].Life;
        bool muted=raidSound.mute;
        raidSound.mute=true;
        try
        {
            AdvanceRaid(AresRaid.Delta);
            if(raid.Front[0].Life!=life-raid.Fort.Attack || !reticle.gameObject.activeSelf || calls!=1
                || !raid.Protect() || raid.Protect() || !raid.Focus(2))
                throw new InvalidOperationException("Frontier / Defense / targeting or shields");
            AdvanceRaid(AresRaid.Delta);
            if(!screen.gameObject.activeSelf || !attackers[2].gameObject.activeSelf ||
                isolated.credits!=0 || isolated.settlement.raidWins!=0)
                throw new InvalidOperationException("Frontier / Defense / barrier or premature payment");
        }
        finally {raidSound.mute=muted;}
    }
#endif

    void RaidShot(int lane)
    {
        var aim=attackers[lane].transform.position+Vector3.up*1.05f;
        // The first two emplacements are the hardpoints framing the south gate.
        battery.Fire((salvo++)&1,aim);
        scorch[lane]=1;
        if(!LocalGameSettings.EffectsMuted && cannon)raidSound.PlayOneShot(cannon,.16f);
    }

    void RaiderShot(int lane)
    {
        strike[lane]=1;
        Transform ray=rays[lane];
        Vector3 stop=Rail(lane)+Approach*(raid.Guarded?30.4f:ColonyModel.Rampart)+Vector3.up*1.35f;
        Vector3 from=attackers[lane].transform.localPosition+Vector3.up;
        ray.SetLocalPositionAndRotation(from,Quaternion.LookRotation(stop-from));
        ray.localScale=new Vector3(1,1,Vector3.Distance(stop,from));
        if(!LocalGameSettings.EffectsMuted && impactSound)raidSound.PlayOneShot(impactSound,.28f);
    }

    void Pose(float dt)
    {
        for(int i=0;i<attackers.Length;i++)
        {
            var state=raid.Front[i];
            var enemy=attackers[i];
            bool alive=state.Life>0;
            if(enemy.gameObject.activeSelf!=alive)enemy.gameObject.SetActive(alive);
            if(!alive || raid.Finished)strike[i]=0;
            var ray=rays[i].gameObject;
            if(ray.activeSelf!=(strike[i]>.54f))ray.SetActive(strike[i]>.54f);
            if(!alive)continue;
            var p=Rail(i)+Approach*(ColonyModel.Rampart+state.Distance);
            enemy.transform.localPosition=p+Vector3.up;
            float warn=Mathf.Clamp01(1-state.Reload/9f);
            enemy.Tick(state.Distance>AresRaid.Range(i)?2.4f:0,0,strike[i]-warn,0,scorch[i],dt);
            scorch[i]=Mathf.Max(0,scorch[i]-dt*6);
            strike[i]=Mathf.Max(0,strike[i]-dt*4);
            if(raid.Target==i)
            {
                reticle.localPosition=p+.40f*Vector3.up;
                reticle.localRotation=Quaternion.Euler(0,AresTime.Now*56,0);
            }
        }
        bool aim=raid.Fighting;
        if(reticle.gameObject.activeSelf!=aim)reticle.gameObject.SetActive(aim);
        if(screen.gameObject.activeSelf!=(raid.Guarded && aim))screen.gameObject.SetActive(raid.Guarded && aim);
    }

    void AdvanceRaid(float elapsed)
    {
        remainder+=elapsed;
        while(remainder>=AresRaid.Delta && !raid.Finished)
        {
            remainder-=AresRaid.Delta;
            int previous=raid.Wave;
            raid.Step(discharge,retaliate);
            if(previous!=raid.Wave)Array.Clear(scorch,0,scorch.Length);
            if(raid.Finished || raid.Rest==40)battery.StandDown();
        }
        Pose(elapsed);
        if((readClock-=elapsed)<=0 || raid.Finished)
        {
            readClock=.1f;
            refreshRaid();
            if(raid.Finished)HangarSignals.Flight(raid.Won?HangarSignals.Cue.Arrival:HangarSignals.Cue.Gate);
        }
    }
}
}
