namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.UI;

// One radio on the live pilot. Preview rigs and the training range never bind it.
[DisallowMultipleComponent]
public sealed partial class PilotRadio : MonoBehaviour
{
    internal enum Cue { Jump, Dodge, Reload, Gather, Operate, Wave, Orb, Special }

    readonly struct Line
    {
        public readonly int start, end, replyAt;
        public readonly string pl, en, replyPl, replyEn;
        public Line(int start, int end, string pl, string en, int replyAt=0, string replyPl=null, string replyEn=null)
        {
            this.start=start; this.end=end; this.pl=pl; this.en=en;
            this.replyAt=replyAt; this.replyPl=replyPl; this.replyEn=replyEn;
        }
    }

    // Keep dialogue randomness independent of enemies, loot and mission variants.
    readonly System.Random random = new();
    readonly int[,] previous = new int[5,8];
    WeaponShooting gun;
    PlayerHealth health;
    AudioSource channel;
    ResourceRequest loading;
    AudioClip track;
    FrontierRole role = (FrontierRole)(-1);
    RectTransform caption;
    TextMeshProUGUI label;
    Line playing;
    double replyAt, endAt;
    float next;
    bool reloading;

    internal void Bind(WeaponShooting source)
    {
        gun=source;
        health=GetComponent<PlayerHealth>();
        if(!channel)
        {
            channel=gameObject.AddComponent<AudioSource>();
            channel.playOnAwake=false;
            channel.spatialBlend=0;
            channel.priority=44;
        }
        CheckRole();
    }

    static string Path(FrontierRole pilot) => "FrontierRadio/"+pilot;

    void CheckRole()
    {
        if(role==HeavyPilot.Role)return;
        Silence();
        role=HeavyPilot.Role;
        track=null;
        loading=Resources.LoadAsync<AudioClip>(Path(role));
        next=0;
        reloading=false;
    }

    bool Ready => isActiveAndEnabled && gun && gun.isActiveAndEnabled &&
        gun.playerMovement && gun.playerMovement.isActiveAndEnabled && (!health || !health.IsDead) &&
        Time.timeScale>0 && !MissionTravel.Busy && !ShuttleFlight.Active && !LocalGameSettings.VoicesMuted &&
        !(FieldJobs.Current && FieldJobs.Current.Talking);

    internal void Act(ScoutMotion.Gesture gesture)
    {
        switch(gesture)
        {
            case ScoutMotion.Gesture.Gather: React(Cue.Gather); break;
            case ScoutMotion.Gesture.Operate: React(Cue.Operate); break;
            case ScoutMotion.Gesture.Wave: React(Cue.Wave); break;
            case ScoutMotion.Gesture.Orb: React(Cue.Orb); break;
            case ScoutMotion.Gesture.Special: React(Cue.Special); break;
        }
    }

    static int Choices(FrontierRole pilot, Cue cue)
    {
        if(pilot==FrontierRole.Heavy && cue==Cue.Special)return 0;
#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
        // Preserve the two original Titan shouts on their existing build targets.
        if(pilot==FrontierRole.Heavy && (cue==Cue.Wave || cue==Cue.Orb))return 3;
#endif
        return 2;
    }

    static int Pick(System.Random rng, int count, int last)
    {
        // Store the last variant as 1..n. Zero means this cue hasn't played yet.
        int choice=rng.Next(1,last==0?count+1:count);
        return last!=0 && choice>=last ? choice+1 : choice;
    }

    internal void React(Cue cue)
    {
        if(Time.time<next || !Ready || endAt>0 || !track || role!=HeavyPilot.Role)return;
        int count=Choices(role,cue);
        int chance=cue switch
        {
            Cue.Jump=>25, Cue.Reload=>24, Cue.Dodge=>40, Cue.Special=>78,
            Cue.Operate or Cue.Gather=>62, _=>54
        };
        if(count==0 || random.Next(100)>=chance)return;
        int choice=Pick(random,count,previous[(int)role,(int)cue]);
        AudioClip clip=track;
        Line line;
#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
        if(choice==3)
        {
            bool rush=cue==Cue.Wave;
            clip=Resources.Load<AudioClip>(rush?"FrontierAudio/WalecVoice":"FrontierAudio/NocnaVoice");
            if(!clip)return;
            line=rush ? new Line(0,clip.samples,"Z drogi, bo asfalt kładę!","Out of my way, I'm paving the road!")
                      : new Line(0,clip.samples,"Dzisiaj nikt nie ziewa!","Nobody's yawning today!");
        }
        else
#endif
        line=Lines[(int)role][2*(int)cue+choice-1];
        previous[(int)role,(int)cue]=choice;
        channel.volume=choice==3?.46f:.64f;
        Play(clip,line);
        next=Time.time+(float)(endAt-AudioSettings.dspTime)+random.Next(12,25);
    }

    // One decompressed mono track per class. Scheduling the end on the audio
    // clock prevents the next line leaking through during a long render frame.
    void Play(AudioClip clip, Line line)
    {
        playing=line;
        double begin=AudioSettings.dspTime+.06;
        endAt=begin+(double)(line.end-line.start)/clip.frequency;
        replyAt=line.replyAt==0 ? 0 : begin+(double)(line.replyAt-line.start)/clip.frequency;
        channel.clip=clip;
        channel.timeSamples=line.start;
        channel.PlayScheduled(begin);
        channel.SetScheduledEndTime(endAt);
        Show(false);
    }

    void Show(bool baseReply)
    {
        if(!caption)
        {
            var hud=FindAnyObjectByType<PlayerHealthHud>();
            var safe=hud ? hud.transform.Find("HUD Safe Area") as RectTransform : null;
            if(!safe)return;
            caption=(RectTransform)new GameObject("Pilot radio",typeof(RectTransform),typeof(Image)).transform;
            caption.gameObject.layer=safe.gameObject.layer;
            caption.SetParent(safe,false);
            caption.anchorMin=caption.anchorMax=new Vector2(.5f,0);
            caption.anchoredPosition=new Vector2(0,171);
            var card=caption.GetComponent<Image>();
            card.color=new Color32(7,18,31,223);
            card.raycastTarget=false;
            label=new GameObject("Subtitles",typeof(RectTransform),typeof(TextMeshProUGUI)).GetComponent<TextMeshProUGUI>();
            label.gameObject.layer=safe.gameObject.layer;
            label.rectTransform.SetParent(caption,false);
            label.rectTransform.anchorMin=Vector2.zero;
            label.rectTransform.anchorMax=Vector2.one;
            label.rectTransform.offsetMin=new Vector2(12,4);
            label.rectTransform.offsetMax=new Vector2(-12,-4);
            label.raycastTarget=false;
            label.enableAutoSizing=true;
            label.fontSizeMin=17;
            label.fontSizeMax=28;
            label.alignment=TextAlignmentOptions.Center;
        }
        float room=((RectTransform)caption.parent).rect.width-1260;
        caption.sizeDelta=new Vector2(Mathf.Clamp(room,364,650),96);
        string who=baseReply?LocalGameSettings.Text("Baza","Base"):SoloMenu.RoleName(role);
        string color=baseReply?"#FFC267":"#67F1DC";
        string words=baseReply ? LocalGameSettings.Text(playing.replyPl,playing.replyEn) :
            LocalGameSettings.Text(playing.pl,playing.en);
        label.text=$"<color={color}><b>{who}</b></color>\n{words}";
        caption.gameObject.SetActive(true);
    }

    void LateUpdate()
    {
        if(!gun){Silence();return;}
        CheckRole();
        if(loading!=null && loading.isDone)
        {
            track=loading.asset as AudioClip;
            loading=null;
        }
        bool active=gun.ReloadProgress>=0;
        if(active && !reloading)React(Cue.Reload);
        reloading=active;
        if(endAt==0)return;
        double clock=AudioSettings.dspTime;
        if(!Ready || clock>=endAt){Silence();return;}
        if(replyAt>0 && clock>=replyAt)
        {
            replyAt=0;
            Show(true);
        }
    }

    void Silence()
    {
        if(channel && channel.clip){channel.Stop();channel.clip=null;}
        if(caption)caption.gameObject.SetActive(false);
        endAt=replyAt=0;
    }

    void OnDisable()=>Silence();
    void OnDestroy()
    {
        if(caption)Destroy(caption.gameObject);
        if(channel)Destroy(channel);
    }

#if UNITY_EDITOR
    public static void Verify()
    {
        int lines=0,replies=0;
        var rng=new System.Random(534);
        for(int p=0;p<Lines.Length;p++)
        {
            var pilot=(FrontierRole)p;
            var clip=Resources.Load<AudioClip>(Path(pilot));
            if(!clip || clip.channels!=1 || clip.frequency!=16000)
                throw new System.InvalidOperationException("Voice track "+pilot);
            var pcm=new float[clip.samples];
            if(!clip.GetData(pcm,0))throw new System.InvalidOperationException("Missing PCM "+pilot);
            int lastEnd=0;
            for(int i=0;i<8;i++)
            {
                int count=Choices(pilot,(Cue)i);
                if(count==0)continue;
                int last=0;
                for(int trial=0;trial<20;trial++)
                {
                    int choice=Pick(rng,count,last);
                    if(choice==last || choice<1 || choice>count)
                        throw new System.InvalidOperationException("Radio repeated "+pilot);
                    last=choice;
                }
                for(int variant=0;variant<2;variant++)
                {
                    var line=Lines[p][2*i+variant];
                    if(line.start<lastEnd || line.end>pcm.Length || line.end<=line.start ||
                        string.IsNullOrEmpty(line.pl) || string.IsNullOrEmpty(line.en))
                        throw new System.InvalidOperationException("Voice segment "+pilot+" "+i);
                    void Audible(int start,int end)
                    {
                        double power=0;
                        for(int sample=start;sample<end;sample++)power+=pcm[sample]*pcm[sample];
                        if(end<=start || power/(end-start)<.0004)
                            throw new System.InvalidOperationException("Silent radio "+pilot+" "+i);
                    }
                    if(line.replyAt>0)
                    {
                        if(line.replyAt<=line.start || line.replyAt>=line.end ||
                            string.IsNullOrEmpty(line.replyPl) || string.IsNullOrEmpty(line.replyEn))
                            throw new System.InvalidOperationException("Radio reply "+pilot+" "+i);
                        Audible(line.start,line.replyAt);
                        Audible(line.replyAt,line.end);
                        replies++;
                    }
                    else Audible(line.start,line.end);
                    lastEnd=line.end;
                    lines++;
                }
            }
        }
        if(lines!=78 || replies!=10)throw new System.InvalidOperationException("Class voice coverage");
        Debug.Log($"Frontier / Pilot Radio / OK / {Lines.Length} pilots, {lines} reactions, {replies} replies, PL/EN subtitles");
    }
#endif
}
}
