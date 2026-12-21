namespace Frontier.Campaign
{
using UnityEngine;

internal sealed partial class ScoutGear
{
    // All feed renderers are children of the active gun. The gun owns their
    // lifetime, the existing mesh pool owns their geometry and paint changes.
    [SerializeField] MeshRenderer feed, loader, spent;
    [SerializeField] int feedFinish, loaderFinish;
    [SerializeField] FrontierRole feedRole;
    [SerializeField] bool feedLaser;
    float requestedPhase=-1, feedPhase=-1, feedFade;
    bool requestedLaser;
    [System.NonSerialized] GearCopy feedItem;

    internal void SetReload(float progress,bool laser)
    {
        requestedPhase=progress<0 ? -1 : Mathf.Clamp01(progress);
        requestedLaser=laser;
    }

    static float FeedRamp(float phase,float start,float end) =>
        Mathf.SmoothStep(0,1,Mathf.InverseLerp(start,end,phase));

    // The magazine pivots about the palm, so rolling the extracted magazine
    // never separates the world-space hand from the prop.
    internal static Vector3 FeedContact(FrontierRole role,float progress,bool laser)
    {
        bool titan=role==FrontierRole.Heavy;
        Vector3 seated=titan ? new Vector3(-.296f,Axis-.031f,.019f) :
            new Vector3(-.035f,role==FrontierRole.Medic ? -.032f : -.047f,.084f);
        if(progress<=.20f || progress>=.76f)return seated;
        float slide=FeedRamp(progress,.20f,.45f)*(1-FeedRamp(progress,.50f,.68f));
        float press=FeedRamp(progress,.68f,.72f)*(1-FeedRamp(progress,.72f,.76f));
        float swing=slide*slide;
        if(titan)
            return seated+new Vector3((laser ? -.107f : -.132f)*slide+.009f*press,
                -.035f*swing,-.04f*swing);
        float travel=laser ? .123f : role switch
        {
            FrontierRole.Medic=>.099f,
            FrontierRole.Scout=>.115f,
            FrontierRole.Technician=>.139f,
            _=>.132f
        };
        return seated+new Vector3(-.082f*swing,-travel*slide+.007f*press,-.035f*swing);
    }

    void UpdateFeed(bool dead)
    {
        if(!emitter)return;
        var role=HeavyPilot.Role;
        // GearLibrary.Find scans by ID. Only query it on a weapon change.
        var item=changingWeapon ? feedItem : dressedBag!=null && (uint)dressedBag.active<dressedBag.items.Count
            ? dressedBag.Current : null;
        bool laser=item==null ? requestedLaser : item==feedItem ? feedLaser :
            dressedBag.Definition.category==GearKind.Laser;
        bool swapped=feedItem!=item;
        feedItem=item;
        bool changed=feedRole!=role || feedLaser!=laser;
        if(changed)
        {
            if(feedRole!=role)loaderFinish=-1;
            feedFinish=-1;
            feedRole=role;
            feedLaser=laser;
        }
        if(dead || changed || swapped || !emitter.enabled || !emitter.gameObject.activeSelf)
        {
            feedPhase=-1;
            feedFade=0;
        }
        else if(requestedPhase>=0)
        {
            feedPhase=requestedPhase;
            feedFade=1;
        }
        else
        {
            // A shot or an interrupted reload eases back to the supported pose.
            feedFade=Mathf.MoveTowards(feedFade,0,Time.deltaTime*10);
            if(feedFade<=0)feedPhase=-1;
        }

        int paint=heavy ? cycloneFinish : primaryFinish;
        if(!feed)
        {
            var shape=new Builder();
            BuildFeed(shape);
            shape.PaintShell(paint);
            feed=Attach(shape,"Removable feed",emitter.transform);
            feedFinish=paint;
        }
        if(feed.transform.parent!=emitter.transform)feed.transform.SetParent(emitter.transform,false);
        if(feedFinish!=paint)
        {
            Refinish(feed,ref feedFinish,paint,BuildFeed);
            if(spent)spent.GetComponent<MeshFilter>().sharedMesh=feed.GetComponent<MeshFilter>().sharedMesh;
        }
        feed.enabled=!dead && emitter.enabled;

        Vector3 seated=FeedContact(role,0,laser);
        Vector3 palm=Vector3.Lerp(seated,FeedContact(role,feedPhase,laser),feedFade);
        float tilt=FeedRamp(feedPhase,.29f,.45f)*(1-FeedRamp(feedPhase,.50f,.62f))*feedFade;
        var turn=Quaternion.Euler(tilt*(laser ? -16 : 12),tilt*15,tilt*(heavy ? -11 : 18));
        ExchangeFeed(palm,turn);

        // Only the camera hand is procedural. TPP and Top use the character rig.
        bool show=view && feed.enabled && emitter.gameObject.activeSelf;
        if(loader)loader.enabled=show;
        if(!show)return;
        if(!loader)
        {
            var shape=new Builder();
            BuildLoader(shape);
            shape.PaintShell(handFinish);
            loader=Attach(shape,"Left loading glove",emitter.transform);
            loaderFinish=handFinish;
        }
        if(loader.transform.parent!=emitter.transform)loader.transform.SetParent(emitter.transform,false);
        if(loaderFinish!=handFinish)Refinish(loader,ref loaderFinish,handFinish,BuildLoader);
        // Keep the off hand braced in FPS between reloads. A visible sleeve must
        // continue below the frame, even when the weapon rolls toward the camera.
        float grip=FeedRamp(feedPhase,0,.20f)*(1-FeedRamp(feedPhase,.76f,1))*feedFade;
        var rest=heavy ? CycloneSupportCenter : new Vector3(SupportCenter.x,-.001f,
            role==FrontierRole.Medic ? .151f : role==FrontierRole.Scout ? .212f :
            role==FrontierRole.Technician ? .174f : SupportCenter.z);
        loaderContact=Vector3.Lerp(rest,palm,grip) +
            new Vector3(-.044f,-.043f,0)*(4*grip*(1-grip));
        loaderTwist=Quaternion.Slerp(Quaternion.Euler(-28,44,55),turn*Quaternion.Euler(-14,28,81),grip);
    }

    Vector3 loaderContact;
    Quaternion loaderTwist;

    void PoseLoader(Transform gun,float framing)
    {
        if(!loader || !loader.enabled)return;
        // The elbow stays low on the left side of the camera. Preserve twist
        // around the forearm while pointing the cuff away from the contact.
        Vector3 forearm=heavy ? new Vector3(-.231f,-.166f,-.323f) : new Vector3(-.04f,-.062f,-.318f);
        Vector3 outOfView=new Vector3(heavy ? -.24f : -.48f,-.94f*framing,-.78f);
        Vector3 direction=Quaternion.Inverse(gun.localRotation)*outOfView;
        var rotation=Quaternion.FromToRotation(loaderTwist*forearm,direction)*loaderTwist;
        var hand=loaderContact;
        if(!heavy)hand+=rotation*new Vector3(0,.01f,-.063f);
        loader.transform.SetLocalPositionAndRotation(hand,rotation);
    }

    void ExchangeFeed(Vector3 palm,Quaternion turn)
    {
        // Release the old cartridge, bring the spare up from below the glove.
        // Reuse the same pair on every reload, sharing a single mesh and paint.
        bool dropping=feedPhase>=.45f && feedPhase<.69f && feedFade>=1;
        if(spent)spent.enabled=dropping;
        if(dropping)
        {
            if(!spent)
            {
                spent=Object.Instantiate(feed,emitter.transform);
                spent.name="Ejected feed";
            }
            if(spent.transform.parent!=emitter.transform)spent.transform.SetParent(emitter.transform,false);
            float t=Mathf.InverseLerp(.45f,.69f,feedPhase);
            var exit=FeedContact(feedRole,.45f,feedLaser);
            var fall=new Vector3(-.14f*t,-.65f*t*t-.07f*t,-.035f*t);
            var tumble=Quaternion.Euler((feedLaser ? -16 : 12)+100*t,15+25*t,(heavy ? -11 : 18)-80*t);
            spent.transform.SetLocalPositionAndRotation(exit+fall,tumble);
            spent.transform.localScale=Vector3.one*(1-FeedRamp(t,.74f,1));
            palm+=new Vector3(-.17f,-.21f,-.084f)*(1-FeedRamp(feedPhase,.45f,.50f));
        }
        feed.transform.SetLocalPositionAndRotation(palm,turn);
    }

    void PoseFeed(Transform gun,float framing)
    {
        if(feedPhase<0){PoseLoader(gun,framing);return;}
        float t=FeedRamp(feedPhase,0,.19f)*(1-FeedRamp(feedPhase,.77f,1))*feedFade;
        var hold=heavy ? new Vector3(.186f,-.056f*framing,.61f) :
            new Vector3(.083f,-.115f*framing,.514f);
        float roll=heavy ? -31 : feedLaser ? -48 : -38;
        var turn=Quaternion.Euler(heavy ? -6 : -9,heavy ? 12 : 21,roll);
        gun.SetLocalPositionAndRotation(Vector3.Lerp(gun.localPosition,hold,t),
            Quaternion.Slerp(gun.localRotation,turn,t));
        PoseLoader(gun,framing);
    }

    void BuildLoader(Builder shape)
    {
        if(heavy)BuildProsthetic(shape);
        else BuildGlove(shape);
        if(heavy)
            shape.Loft(Graphite,new Ring(.315f,-.25f,-.47f,.085f,.078f),
                new Ring(.231f,-.166f,-.323f,.091f,.081f),new Ring(.219f,-.157f,-.306f,.085f,.077f));
        else
            shape.Loft(Canvas,new Ring(.068f,-.096f,-.432f,.072f,.062f),
                new Ring(.04f,-.062f,-.255f,.067f,.059f),new Ring(.036f,-.056f,-.238f,.062f,.054f));
        shape.Mirror();
    }

    void BuildFeed(Builder b)
    {
        if(heavy)
        {
            // The belt box and the laser capacitor use the same receiver.
            if(feedLaser)
            {
                Arc(b,.06f,0,-.093f,.092f,.001f,.063f,Graphite);
                Arc(b,.06f,0,-.067f,.067f,.001f,.065f,Glow);
                for(int i=-1;i<=1;i++)
                    Arc(b,.06f,0,.066f*i-.009f,.066f*i+.009f,.063f,.071f,Alloy);
                Arc(b,.06f,0,-.1f,-.091f,.016f,.048f,Gauge);
            }
            else
            {
                b.Plate(.062f,-.014f,0,.122f,.137f,.18f,.016f,Graphite);
                b.Plate(.062f,.052f,0,.13f,.021f,.186f,.007f,Alloy);
                b.Plate(.001f,-.012f,0,.012f,.106f,.05f,.004f,Oxide);
                for(int j=0;j<6;j++)
                {
                    float x=.017f+j*.018f;
                    Arc(b,x,.071f,-.078f,.027f,.001f,.008f,Gold,0,360,8);
                    Arc(b,x,.071f,.023f,.039f,.001f,.009f,Gunmetal,0,360,8);
                    Arc(b,x,.071f,.039f,.064f,.001f,.006f,Oxide,0,360,8);
                }
            }
            return;
        }
        bool compact=feedRole==FrontierRole.Medic;
        float width=feedRole==FrontierRole.Technician ? .065f : compact ? .046f : .054f;
        float bottom=compact ? -.019f : feedRole==FrontierRole.Scout ? -.023f : -.047f;
        float top=compact ? .072f : .09f;
        var trim=feedLaser || compact ? Glow : feedRole==FrontierRole.Scout ? Gold : Oxide;
        b.Plate(.035f,(top+bottom)*.5f,0,width,top-bottom,.065f,.007f,Graphite);
        b.Plate(.035f,bottom,0,width+.005f,.015f,.07f,.004f,trim);
        b.Plate(.035f,top,0,width-.004f,.012f,.06f,.004f,Alloy);
        for(int i=-1;i<=1;i+=2)
        {
            float x=.035f+i*width*.5f;
            for(int j=-1;j<=1;j++)
                b.Plate(x,.015f,.017f*j,.004f,.05f,.009f,.002f,feedLaser ? Gauge : Alloy);
        }
        b.Plate(.035f,.023f,-.033f,width*.61f,.009f,.004f,.001f,trim);
    }
}
}
