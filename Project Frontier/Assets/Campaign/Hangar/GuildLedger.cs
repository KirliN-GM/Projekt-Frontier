namespace Frontier.Campaign
{
using System;
using System.Collections.Generic;
using System.Text;
using UnityEngine;

// The commander owns the roster. A member saves only the last snapshot.
// Other members' installation IDs never appear in the snapshots.
[Serializable]
internal sealed class GuildLedger
{
    const string Key="Frontier_Guild_v1", PilotKey="Frontier_GuildPilot_v1";
    public string id, name;
    public string[] pilots;
    public string[] keys; // commander's local list only
    public int self, limit;
    internal bool Leader => self==0;
    internal static int Capacity(int radar)=>radar<=0?0:3+Math.Min(20,radar);
    internal static bool Id(string text)=>Guid.TryParseExact(text,"N",out _);
    internal static string Clean(string raw)
    {
        if(string.IsNullOrEmpty(raw))return "";
        var clean=new StringBuilder(20);
        foreach(var c in raw)
        {
            if(char.IsLetterOrDigit(c) || c=='-' || c=='_' || c==' ')clean.Append(c);
            if(clean.Length==20)break;
        }
        return clean.ToString().Trim();
    }
    internal static string LocalPilot()
    {
        var key=PlayerPrefs.GetString(PilotKey,"");
        if(Id(key))return key;
        key=Guid.NewGuid().ToString("N");
        PlayerPrefs.SetString(PilotKey,key);
        PlayerPrefs.Save();
        return key;
    }
    internal static GuildLedger Found(string title,string pilot,string nick,int radar)
    {
        title=Clean(title);
        if(title.Length<3 || radar<=0 || !Id(pilot))return null;
        return new GuildLedger {id=Guid.NewGuid().ToString("N"),name=title,
            pilots=new[]{Clean(nick)},keys=new[]{pilot},self=0,limit=Capacity(radar)};
    }
    internal bool Valid()
    {
        if(!Id(id) || string.IsNullOrEmpty(name) || name.Length<3 || name!=Clean(name) ||
           pilots==null || self<0 || self>=pilots.Length || limit<4 || limit>Capacity(20) ||
           pilots.Length>limit || Array.Exists(pilots,p=>string.IsNullOrEmpty(p) || p!=Clean(p)))return false;
        return !Leader || (keys!=null && keys.Length==pilots.Length && Array.TrueForAll(keys,Id) &&
            new HashSet<string>(keys).Count==keys.Length);
    }
    internal static GuildLedger Load()
    {
        if(!PlayerPrefs.HasKey(Key))return null;
        try
        {
            var data=JsonUtility.FromJson<GuildLedger>(PlayerPrefs.GetString(Key,""));
            return data!=null && data.Valid()?data:null;
        }
        catch(ArgumentException){return null;}
    }
    internal static void Save(GuildLedger crew)
    {
        if(crew==null)PlayerPrefs.DeleteKey(Key);
        else if(crew.Valid())PlayerPrefs.SetString(Key,JsonUtility.ToJson(crew));
        else return;
        PlayerPrefs.Save();
    }
    internal void Remove(int slot)
    {
        if(!Leader || slot<1 || slot>=pilots.Length)return;
        int n=pilots.Length-slot-1;
        Array.Copy(pilots,slot+1,pilots,slot,n);
        Array.Copy(keys,slot+1,keys,slot,n);
        Array.Resize(ref pilots,pilots.Length-1);
        Array.Resize(ref keys,keys.Length-1);
    }

    [Serializable]
    internal sealed class Request
    {
        public const int Join=1, Sync=2, Leave=3;
        public string nonce,pilot,nick,guild;
        public int operation;
        internal static Request Make(int op,string pilot,string nick,GuildLedger roster) =>
            new Request{nonce=Guid.NewGuid().ToString("N"),pilot=pilot,nick=Clean(nick),operation=op,guild=roster?.id??""};
    }
    [Serializable]
    internal sealed class Reply
    {
        public const int Ok=1, WrongGuild=2, Full=3, Missing=4, Left=5;
        public int status;
        public string nonce;
        public GuildLedger snapshot;
    }
    internal Reply Process(Request r,out bool changed)
    {
        changed=false;
        if(!Leader || r==null || !Id(r.nonce) || !Id(r.pilot) || r.pilot==keys[0] ||
           r.operation<Request.Join || r.operation>Request.Leave || string.IsNullOrEmpty(r.nick) ||
           r.nick!=Clean(r.nick))return null;
        var reply=new Reply{nonce=r.nonce,status=Reply.WrongGuild};
        if(r.operation==Request.Join?!string.IsNullOrEmpty(r.guild):r.guild!=id)return reply;
        int slot=Array.IndexOf(keys,r.pilot);
        if(r.operation==Request.Leave)
        {
            if(slot>0){Remove(slot);changed=true;}
            reply.status=Reply.Left;
            return reply;
        }
        if(slot<0)
        {
            if(r.operation==Request.Sync){reply.status=Reply.Missing;return reply;}
            if(pilots.Length>=limit){reply.status=Reply.Full;return reply;}
            slot=pilots.Length;
            Array.Resize(ref pilots,slot+1);
            Array.Resize(ref keys,slot+1);
            keys[slot]=r.pilot;
        }
        if(pilots[slot]!=r.nick){pilots[slot]=r.nick;changed=true;}
        reply.status=Reply.Ok;
        reply.snapshot=new GuildLedger{id=id,name=name,limit=limit,pilots=(string[])pilots.Clone(),self=slot};
        return reply;
    }
}
}

