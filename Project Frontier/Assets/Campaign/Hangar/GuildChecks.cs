#if UNITY_EDITOR
namespace Frontier.Campaign
{
using System;
using System.Net;
using UnityEngine;
using Request=GuildLedger.Request;
using Reply=GuildLedger.Reply;

public sealed partial class SoloMenu
{
    // Private fixtures only. Do not write to PlayerPrefs or open network sockets.
    internal void VerifyGuild()
    {
        static void Expect(bool ok,string part)
        {
            if(!ok)throw new InvalidOperationException("Frontier / Radar / "+part);
        }
        static string Id()=>Guid.NewGuid().ToString("N");
        Expect(GuildLedger.Found("Test",Id(),"Leader",0)==null &&
            GuildLedger.Found("--",Id(),"Leader",1)==null,"unlock and name");
        for(int i=1;i<=20;i++)Expect(GuildLedger.Capacity(i)==3+i,"capacity "+i);
        var crew=GuildLedger.Found("Łowcy",Id(),"Leader",1);
        Expect(crew.Valid() && crew.Leader && crew.pilots.Length==1,"create");
        var key=new byte[]{14,0,9,147,55,18,202,4};
        var ip=IPAddress.Parse("192.168.3.31");
        string code=GuildLink.Code(ip,key);
        Expect(GuildLink.Decode(code.ToLowerInvariant(),out var check,out var received) &&
            ip.Equals(check) && Convert.ToBase64String(received)==Convert.ToBase64String(key),"code");
        Expect(!GuildLink.Decode("bad",out _,out _) &&
            !GuildLink.Decode(GuildLink.Code(IPAddress.Loopback,key),out _,out _),"invalid code");
        var join=Request.Make(Request.Join,Id(),"First",null);
        var bytes=GuildLink.Pack(join,key);
        var request=GuildLink.Read<Request>(bytes,bytes.Length,received);
        bytes[0]^=1;
        Expect(GuildLink.Read<Request>(bytes,bytes.Length,received)==null,"bad tag");
        var reply=crew.Process(request,out bool changed);
        Expect(changed && reply.status==Reply.Ok && reply.nonce==join.nonce &&
            reply.snapshot.Valid() && !reply.snapshot.Leader && reply.snapshot.keys==null,"join");
        var outgoing=GuildLink.Pack(reply,key);
        var member=GuildLink.Read<Reply>(outgoing,outgoing.Length,key).snapshot;
        Expect(member.Valid() && member.self==1 && member.pilots[1]=="First","receive roster");
        crew.Process(request,out changed);
        Expect(!changed && crew.pilots.Length==2,"idempotent retry");
        for(int n=2;n<=3;n++)crew.Process(Request.Make(Request.Join,Id(),"Guest"+n,null),out _);
        Expect(crew.Process(Request.Make(Request.Join,Id(),"Extra",null),out _).status==Reply.Full,"full");
        var sync=Request.Make(Request.Sync,join.pilot,"Second",member);
        Expect(crew.Process(sync,out changed).snapshot.pilots.Length==4 && changed &&
            crew.pilots[1]=="Second" && member.pilots.Length==2,"refresh");
        crew=JsonUtility.FromJson<GuildLedger>(JsonUtility.ToJson(crew));
        Expect(crew.Valid() && crew.Leader && crew.keys[1]==join.pilot,"restore");

        void Screen(GuildLedger fixture,string button)
        {
            var original=stage;
            try
            {
                stage=Box("Probe radar",deckRoot);stage.sizeDelta=deckRoot.sizeDelta;
                GuildConsole(fixture,1);
                Expect(stage.Find(button) && !stage.GetComponent<GuildLink>().Open,button);
            }
            finally
            {
                stage.gameObject.SetActive(false);Destroy(stage.gameObject);stage=original;
            }
        }
        Screen(null,"Guild.Join");
        Screen(crew,"Guild.Invite");
        Screen(member,"Guild.Leave");
        var leave=Request.Make(Request.Leave,join.pilot,"First",member);
        Expect(crew.Process(leave,out changed).status==Reply.Left && changed && crew.Valid() &&
            crew.pilots.Length==3 && crew.pilots[1]=="Guest2","leave");
        Expect(crew.Process(sync,out _).status==Reply.Missing,"member removed");
        Debug.Log("Frontier / Radar / OK / 20 levels, 3 screens, invitation, roster and serialization (offline)");
    }
}
}
#endif
