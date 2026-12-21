using UnityEngine;
using static UnityEngine.Mathf;
using static FoeCatalog;

// Intent is locked at the first visible tell. Most projectiles fly several
// frames so taking cover, jumping, or dodging can still prevent a hit.
public sealed partial class FoeAgent
{
    Move[] kit;
    Move current;
    FoeSignals signals;
    Vector3 origin,axis,point;
    int cursor,index,beat,phase,walls;
    float readyAt,lockedAt,period,fireAt,lastRelease=-2,reach,travel,force;
    readonly Vector3[] zones=new Vector3[9];
    int zoneCount;
    struct Bolt
    {
        public Vector3 position,direction;
        public float left,speed,radius,damage;
        public Color tint;
    }
    Bolt[] shots;
    int volleyCount;
    public int AttacksStarted { get; private set; }
    public bool WindingUp=>current!=null && beat==0;
    float Pose=>WindingUp?-Clamp01((Time.time-lockedAt)/period):Clamp01(1-(Time.time-lastRelease)*4);
    public string Hint
    {
        get
        {
            if(current is BossMove special)return special.Hint(beat);
            if(current!=null)return current.Name;
            if(Time.time<transitionEnd)return ((BossMove)kit[0]).Hint(0);
            if(Armor<=0)return LocalGameSettings.Text("Pancerz przebity","Armor broken");
            int key=CeilToInt(Armor)*(LocalGameSettings.English?1:-1);
            if(lastArmor!=key || armorHint==null)
            {
                lastArmor=key;
                armorHint=LocalGameSettings.Text("Pancerz  ","Armor  ")+CeilToInt(Armor)+" / "+CeilToInt(MaxArmor);
            }
            return armorHint;
        }
    }
    static Vector3 Flat(Vector3 v){v.y=0;return v;}
    static Vector3 Spin(Vector3 v,float degrees)=>Quaternion.Euler(0,degrees,0)*v;
    int floorMask;
    int FireMask => walls | floorMask;
    bool Blocked(Vector3 from,Vector3 to)=>Physics.Linecast(from,to,FireMask,QueryTriggerInteraction.Ignore);
    static bool Ranged(Move move)=>move.kind is Style.Shot or Style.Blast;
    bool HasDecks => Campaign && Frontier.Campaign.GantryGuard.HasDecks(Map);
    bool SplitDeck => HasDecks && Abs(transform.position.y-Ground(Target.position)-1)>2.2f;

    public void CancelAttack()
    {
        current=null;
        transitionEnd=0;
        volleyCount=0;
        beat=0;
        lastRelease=-2;
        readyAt=Time.time+.52f;
    }

    float transitionEnd;
    void Fight()
    {
        if(current!=null){Resolve();return;}
        if(Boss && volleyCount==0)
        {
            int next=BossPhases.Stage(Integrity);
            if(next>phase)
            {
                phase=next;
                kit=BossPhases.For(Id,Map).Rotation(phase);
                cursor=0;
                transitionEnd=Time.time+1.05f;
                readyAt=Max(readyAt,transitionEnd);
            }
            if(Time.time<transitionEnd)
            {
                if(!signals)signals=FoeSignals.For(Target);
                signals.Ring(this,transform.position,transform.forward,Radius+.25f+(transitionEnd-Time.time),
                    0,180,phase==1?Color.cyan:Color.magenta);
                return;
            }
        }
        if(HasDecks && floorMask==0)floorMask=LayerMask.GetMask("Ground");
        bool rangedOnly=motor.OnGantry || SplitDeck;
        int choice=cursor;
        if(rangedOnly && !Ranged(kit[choice]))
        {
            for(int i=1;i<kit.Length;i++)
            {
                int alt=(cursor+i)%kit.Length;
                if(Ranged(kit[alt])){choice=alt;break;}
            }
        }
        var move=kit[choice];
        float stop=move.kind switch {
            Style.Cut=>move.reach*.75f,Style.Nova=>move.reach*.72f,
            Style.Dash=>move.reach*.65f,Style.Bomb=>move.reach*.55f,
            _=>Min(move.reach*.74f,Boss?14:9.5f)
        };
        // Finish recoil before walking. Keep a little distance from a swing
        // while closing, even if another member of the squad has the cue.
        bool recovering=Time.time-lastRelease<.27f;
        if(recovering)return;
        bool inCover=motor.TakeCover(Ranged(move) && !rangedOnly ? move.reach : 0);
        if(!inCover)motor.Pursue(Max(Radius+.47f,stop),true,move.kind);
        if(motor.UnderCover || Evading || Time.time<readyAt || volleyCount>0)return;
        if((rangedOnly || SplitDeck) && !Ranged(move))return;
        Vector3 p=Target.position;
        var gap=Flat(p-transform.position);
        float dist=gap.magnitude;
        if(dist<.01f || Blocked(transform.position,p))return;

        // A ranged opener can alternate with melee. When the player kites a
        // melee preparation, try a ranged action after a short pursuit.
        if(!InReach(move,dist))
        {
            if(Time.time<readyAt+(Boss?2.3f:1.75f))return;
            int first=choice;
            for(int i=1;i<kit.Length;i++)
            {
                int alt=(first+i)%kit.Length;
                if((rangedOnly || SplitDeck) && !Ranged(kit[alt]))continue;
                if(!InReach(kit[alt],dist))continue;
                choice=alt;
                break;
            }
            if(choice==first)return;
        }
        if(!signals)signals=FoeSignals.For(Target);
        if(Time.time<signals.NextCue)return;
        if(Vector3.Dot(transform.forward,gap/dist)<.55f)return;

        motor.BeginVolley();
        current=kit[choice];
        index=phase==0?choice:current is BossMove?4:System.Array.IndexOf(Techniques(Id,Map),current);
        cursor=(choice+1)%kit.Length;
        AttacksStarted++;
        // Ease swarm damage on early missions while keeping epic and boss patterns intact.
        float pressure=Campaign && Rank<2 ? Lerp(.82f,.95f,Clamp01((Map-1)/9f)) : 1f;
        force=current.power*(1+.055f*(Map-1))*(1+.04f*phase)*pressure;
        origin=transform.position;
        axis=gap/dist;
        point=p;
        point.y=Ground(p)+1;
        transform.rotation=Quaternion.LookRotation(axis);
        period=current.delay*(1-.09f*phase);
        lockedAt=Time.time;
        fireAt=lockedAt+period;
        signals.NextCue=lockedAt+(Group>0?.47f:.32f);
        reach=Min(current.reach,dist+1.6f);
        if(current.kind==Style.Dash && Physics.SphereCast(origin,Min(Radius,.48f),axis,out var wall,reach,walls,QueryTriggerInteraction.Ignore))
            reach=Max(.05f,wall.distance-.05f);
        travel=0;beat=0;
        LockZones();
        Tell(.06f);
    }

    static bool InReach(Move m,float d)=>d<=m.reach*(m.kind==Style.Bomb?.7f:m.kind==Style.Cut?.93f:1);

    void LockZones()
    {
        zoneCount=0;
        if(current.kind!=Style.Blast)return;
        if(current is BossMove special)
        {
            zoneCount=special.Place(zones,point,axis,beat);
            return;
        }
        float stride=current.width*1.83f;
        var left=Vector3.Cross(axis,Vector3.up)*stride;
        var front=axis*stride;
        void Add(Vector3 position)=>zones[zoneCount++]=position;
        switch(current.pattern)
        {
            case Pattern.Pair: Add(point+left*.54f);Add(point-left*.54f);break;
            case Pattern.Seam:
                for(int i=-2;i<=2;i++)Add(point+front*i*.86f);
                break;
            case Pattern.Wall:
                for(int i=-2;i<=2;i++)Add(point+left*i*.93f);
                break;
            case Pattern.Cross:
                Add(point);Add(point+front);Add(point-front);Add(point+left);Add(point-left);
                break;
            // The head spans the target. Step straight away from the caster
            // to clear it. Warning rings and hits both use this locked T.
            case Pattern.Anvil:
                for(int i=-2;i<=2;i++)Add(point+left*i);
                Add(point-front);Add(point-front*2);
                break;
            // A horseshoe leaves one exit directly toward the caster.
            case Pattern.Lockdown:
                Add(point);
                for(int i=-1;i<=1;i++)
                {
                    Add(point+left*1.35f+front*i);
                    Add(point-left*1.35f+front*i);
                }
                Add(point+front*1.38f);
                break;
            // Molten metal follows the inlet and forks into two casting channels.
            // Both lateral exits stay clear as the pilot steps out of the junction.
            case Pattern.Pour:
                Add(point);
                for(int i=1;i<=2;i++)
                {
                    Add(point-front*i);
                    Add(point+(front+left)*(.7f*i));
                    Add(point+(front-left)*(.7f*i));
                }
                break;
            case Pattern.Chorus:
                // Two arcs of sound. Leave the two exits along the left/right axis.
                Add(point);
                for(int s=-1;s<=1;s+=2) {
                    Add(point+front*(s*1.6f));
                    Add(point+front*s+left*1.23f);
                    Add(point+front*s-left*1.23f);
                }
                break;
            case Pattern.Glacier:
                Add(point);
                for(int s=-1;s<=1;s+=2)
                {
                    Add(point+(front+left*s)*.8f);
                    Add(point+(front+left*s)*1.6f);
                    Add(point-front+left*s*.52f);
                }
                break;
            case Pattern.Battery:
                // The gun line closes both flanks and the outer arc. Advance toward the gun.
                for(int row=0;row<3;row++)
                    for(int i=row-2;i<=2-row;i++)
                        Add(point+front*row+left*i);
                break;
            case Pattern.Grid:
                for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++)Add(point+(front*i+left*j)*1.12f);
                break;
            case Pattern.Flower:
                Add(point);
                for(int i=0;i<6;i++)Add(point+Spin(front,i*60));
                break;
            case Pattern.Triangle:
                Add(point+front*.71f);Add(point-front*.4f+left*.69f);Add(point-front*.4f-left*.69f);
                break;
            case Pattern.Scatter:
                Add(point);Add(point+left+front*.52f);Add(point-left*.8f-front);Add(point+front*1.21f-left*.58f);
                break;
            default:Add(point);break;
        }
    }

    float ZoneRadius=>current.width*(current.pattern==Pattern.Echo && beat>0?1.77f:1);
    float Inner=>current.kind==Style.Nova?current.width:0;
    float Angle=>current.kind==Style.Cut?current.width:180;
    Vector3 Blade=>current.kind==Style.Cut && current.count>1 ? Spin(axis,(beat%2==0?1:-1)*Angle*.33f):axis;
    Vector3 Aim(int i)
    {
        var dir=Spin(axis,(i-(current.count-1)*.5f)*current.width);
        float rise=(point.y-origin.y)/Max(.1f,Flat(point-origin).magnitude);
        return (dir+Vector3.up*rise).normalized;
    }
    void Tell(float t)
    {
        Color color=Color.Lerp(new Color(.98f,.38f,.04f),new Color(1,.044f,.017f),t)*(.61f+.39f*t);
        if(current is BossMove)color=Color.Lerp(phase==1?Color.cyan:Color.magenta,Color.red,t);
        if(current.kind==Style.Dash)
            signals.Lane(this,origin,axis,reach,current.width,color);
        else if(current.kind==Style.Shot)
        {
            float len=Min(reach,9);
            for(int i=0;i<current.count;i++)
            {
                if(current.width==0 && i>0)break;
                signals.Stroke(origin,origin+Aim(i)*len,.018f+.025f*t,color*.64f);
            }
        }
        else if(current.kind==Style.Blast)
        {
            for(int i=0;i<zoneCount;i++)signals.Ring(this,zones[i],axis,ZoneRadius,0,180,color);
        }
        else signals.Ring(this,origin,Blade,current.reach,Inner,Angle,color);
    }

    void Resolve()
    {
        if(current.kind==Style.Dash && beat>0){Rush();return;}
        if(Time.time<fireAt)
        {
            if(beat==0 || current.kind!=Style.Shot)
                Tell(Clamp01(1-(fireAt-Time.time)/(beat==0?period:current.interval)));
            return;
        }
        lastRelease=Time.time;
        if(beat==0 || current.kind!=Style.Shot || current.interval>=.2f || (current.interval>=.08f && beat%3==0))sound.Strike((int)current.kind,index);
        if(current.kind==Style.Dash){beat=1;Rush();return;}
        if(current.kind==Style.Shot)
        {
            do Launch(beat++);
            while(current.interval==0 && beat<current.count);
        }
        else
        {
            Tell(1);
            if(HitsArea(Target.position,out var impactOrigin))Hurt(force,impactOrigin);
            if(current.kind==Style.Bomb)
            {
                if(Campaign)Frontier.Campaign.FrontierAbilityFX.Overload(origin,current.reach,Id>=19);
                Suicide();
                return;
            }
            beat++;
            if(current is BossMove && beat<current.count)LockZones();
        }
        if(beat>=current.count)Finish();
        else fireAt=Time.time+current.interval;
    }
    void Finish()
    {
        lastRelease=Time.time;
        readyAt=Time.time+(Boss?1.16f-.19f*phase:Rank==2?1.37f:Rank==1?1.66f:1.96f)
            *Max(.72f,1-.022f*(Map-1));
        current=null;
    }

    bool HitsArea(Vector3 hero,out Vector3 impactOrigin)
    {
        impactOrigin=origin;
        if(hero.y-Ground(hero)>1.75f || Blocked(origin,hero) || (!Ranged(current) && SplitDeck))return false;
        if(current.kind==Style.Blast)
        {
            for(int i=0;i<zoneCount;i++)
                if(Flat(hero-zones[i]).sqrMagnitude<=ZoneRadius*ZoneRadius){impactOrigin=zones[i];return true;}
            return false;
        }
        Vector3 diff=Flat(hero-origin);
        float d=diff.magnitude;
        return d>=Inner && d<=current.reach && (Angle>=179 || Vector3.Dot(diff,Blade)>=d*Cos(Angle*Deg2Rad));
    }

    void Rush()
    {
        float step=Min(Max(0,reach-travel),current.speed*Time.deltaTime);
        Vector3 start=transform.position;
        Vector3 moved=motor.Slide(axis*step);
        float along=Max(0,Vector3.Dot(moved,axis));
        travel+=along;
        Tell(1);
        Vector3 dir=Flat(Target.position-start);
        float separation=Clamp(Vector3.Dot(dir,axis),0,along);
        float span=Max(Radius+.48f,current.width);
        bool hit=!SplitDeck && (dir-axis*separation).sqrMagnitude<=span*span && Vector3.Dot(dir,axis)>=-.1f &&
            Target.position.y-Ground(Target.position)<(Boss?2.55f:1.92f) && !Blocked(start,Target.position);
        if(hit)Hurt(force,start);
        if(hit || travel>=reach-.025f || along<step*.32f || Time.time>fireAt+1.5f)Finish();
    }

    void Launch(int number)
    {
        shots??=new Bolt[10];
        Vector3 aim=Aim(number);
        Vector3 muzzle=origin+aim*Min(Radius,.78f);
        if(Blocked(origin,muzzle))return;
        shots[volleyCount++]=new Bolt{
            position=muzzle,direction=aim,left=current.reach+1.5f,
            radius=Id==7?.36f:Id==22?.125f:Boss?.23f:.156f,speed=current.speed,damage=force,
            tint=Id>=19?new Color(.98f,.32f,.03f):Id==7 || Id==4?new Color(.86f,.05f,1):new Color(.59f,.86f,.11f)
        };
    }

    void AdvanceShots()
    {
        if(!TargetAlive || Returning || !Active || !signals){volleyCount=0;return;}
        for(int i=volleyCount-1;i>=0;i--)
        {
            ref var s=ref shots[i];
            float step=Min(s.left,s.speed*Time.deltaTime);
            var p=s.position;
            bool wall=Physics.SphereCast(p,s.radius*.6f,s.direction,out var blocked,step,FireMask,QueryTriggerInteraction.Ignore);
            if(wall)step=blocked.distance;
            Vector3 end=p+s.direction*step;
            // Continuous sweep against the scout capsule, also on low frame rates.
            float t=Clamp(Vector3.Dot(Target.position-p,s.direction),0,step);
            Vector3 offset=Target.position-(p+s.direction*t);
            offset.y=Sign(offset.y)*Max(0,Abs(offset.y)-.49f);
            bool hit=offset.sqrMagnitude<=Pow(.44f+s.radius,2) && !Blocked(p,Target.position);
            signals.Bolt(p-s.direction*.22f,end,s.radius,s.tint);
            s.position=end;
            s.left-=step;
            if(hit)Hurt(s.damage,p-s.direction);
            if(hit || wall || s.left<=.001f)s=shots[--volleyCount];
        }
    }
}

