namespace Frontier.Campaign
{
using System;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Security.Cryptography;
using System.Text;
using UnityEngine;
using Request=GuildLedger.Request;
using Reply=GuildLedger.Reply;

// A foreground invitation on a trusted local network. No directory, scanning,
// broadcast, port forwarding or background service. Each screen owns its socket.
internal sealed class GuildLink : MonoBehaviour
{
    const int Port=41738, Tag=16;
    const string Symbols="0123456789ABCDEFGHJKMNPQRSTVWXYZ";
    Socket channel;
    IPEndPoint remote;
    GuildLedger roster;
    Request request;
    Action<Reply> complete;
    Action updateRoster,failed;
    byte[] key,outgoing;
    readonly byte[] incoming=new byte[2048];
    float retry,expires;
    internal bool Open => channel!=null;

    internal static bool Local(IPAddress ip)
    {
        if(ip==null || ip.AddressFamily!=AddressFamily.InterNetwork)return false;
        var p=ip.GetAddressBytes();
        return p[0]==10 || p[0]==192 && p[1]==168 || p[0]==172 && p[1]>=16 && p[1]<=31;
    }
    static IPAddress LanAddress()
    {
        IPAddress fallback=null;
        foreach(var adapter in NetworkInterface.GetAllNetworkInterfaces())
        {
            if(adapter.OperationalStatus!=OperationalStatus.Up && adapter.OperationalStatus!=OperationalStatus.Unknown)continue;
            if(adapter.NetworkInterfaceType==NetworkInterfaceType.Loopback ||
               adapter.NetworkInterfaceType==NetworkInterfaceType.Tunnel)continue;
            foreach(var ip in adapter.GetIPProperties().UnicastAddresses)
            {
                if(!Local(ip.Address))continue;
                if(adapter.NetworkInterfaceType==NetworkInterfaceType.Wireless80211)return ip.Address;
                if(fallback==null || adapter.NetworkInterfaceType==NetworkInterfaceType.Ethernet)fallback=ip.Address;
            }
        }
        return fallback;
    }

    // Encode the LAN address, a random session secret and a typo check.
    internal static string Code(IPAddress ip,byte[] secret)
    {
        byte[] raw=new byte[13];
        ip.GetAddressBytes().CopyTo(raw,0);
        secret.CopyTo(raw,4);
        for(int i=0;i<12;i++)raw[12]^=raw[i];
        var code=new StringBuilder(24);
        for(int i=0;i<100;i+=5)
        {
            if(i!=0 && i%25==0)code.Append('-');
            int pair=raw[i/8]*256+raw[i/8+1];
            code.Append(Symbols[(pair>>(11-i%8))&31]);
        }
        return code.ToString();
    }
    internal static bool Decode(string text,out IPAddress ip,out byte[] secret)
    {
        ip=null;secret=null;
        text=(text??"").Trim().ToUpperInvariant().Replace("-","").Replace(" ","").Replace('I','1').Replace('O','0').Replace('L','1');
        if(text.Length!=20)return false;
        var raw=new byte[13];
        for(int i=0;i<100;i+=5)
        {
            int value=Symbols.IndexOf(text[i/5]);
            if(value<0)return false;
            int bits=value<<(11-i%8);
            raw[i/8]|=(byte)(bits>>8);raw[i/8+1]|=(byte)(bits&255);
        }
        ip=new IPAddress(new[]{raw[0],raw[1],raw[2],raw[3]});
        if(!Local(ip))return false;
        secret=new byte[8];Array.Copy(raw,4,secret,0,8);
        return Code(ip,secret).Replace("-","")==text;
    }

    // Session tags authenticate small datagrams. They do not encrypt names.
    internal static byte[] Pack(object value,byte[] secret)
    {
        byte[] body=Encoding.UTF8.GetBytes(JsonUtility.ToJson(value));
        using var mac=new HMACSHA256(secret);
        byte[] packet=new byte[body.Length+Tag];
        Array.Copy(mac.ComputeHash(body),packet,Tag);
        body.CopyTo(packet,Tag);
        return packet;
    }
    internal static T Read<T>(byte[] data,int count,byte[] secret) where T:class
    {
        if(count<=Tag || count>data.Length)return null;
        using var mac=new HMACSHA256(secret);
        var digest=mac.ComputeHash(data,Tag,count-Tag);
        int diff=0;
        for(int i=0;i<Tag;i++)diff|=digest[i]^data[i];
        if(diff!=0)return null;
        try{return JsonUtility.FromJson<T>(Encoding.UTF8.GetString(data,Tag,count-Tag));}
        catch(ArgumentException){return null;}
    }
    void Bind(IPAddress ip,int port)
    {
        channel=new Socket(AddressFamily.InterNetwork,SocketType.Dgram,ProtocolType.Udp);
        channel.Blocking=false;
        channel.Bind(new IPEndPoint(ip,port));
    }
    internal string Invite(GuildLedger crew,Action refresh,Action stop)
    {
        if(Open || !crew.Leader)return null;
        try
        {
            var ip=LanAddress();
            if(ip==null)return null;
            key=new byte[8];
            using(var rng=RandomNumberGenerator.Create())rng.GetBytes(key);
            Bind(ip,Port);
            roster=crew;updateRoster=refresh;failed=stop;
            expires=Time.unscaledTime+300;
            return Code(ip,key);
        }
        catch(Exception){Close();return null;}
    }
    internal bool Connect(string code,Request action,Action<Reply> callback,Action timedOut)
    {
        if(Open || !Decode(code,out var address,out key))return false;
        try
        {
            remote=new IPEndPoint(address,Port);
            outgoing=Pack(action,key);
            request=action;complete=callback;failed=timedOut;
            Bind(IPAddress.Any,0);
            retry=0;expires=Time.unscaledTime+6;
            return true;
        }
        catch(Exception){Close();return false;}
    }
    void Update()
    {
        if(!Open)return;
        if(Time.unscaledTime>=expires){Fail();return;}
        try
        {
            if(request!=null && Time.unscaledTime>=retry)
            {
                channel.SendTo(outgoing,remote);
                retry=Time.unscaledTime+.6f;
            }
            // Limit network work per frame. The gameplay clock remains paused.
            for(int i=0;i<4 && Open && channel.Available>0;i++)
            {
                EndPoint sender=new IPEndPoint(IPAddress.Any,0);
                int n=channel.ReceiveFrom(incoming,ref sender);
                if(sender is not IPEndPoint peer || !Local(peer.Address))continue;
                if(roster!=null)
                {
                    if(n>512)continue;
                    var r=Read<Request>(incoming,n,key);
                    var reply=roster.Process(r,out bool changed);
                    if(reply==null)continue;
                    if(changed){GuildLedger.Save(roster);updateRoster?.Invoke();}
                    channel.SendTo(Pack(reply,key),peer);
                    continue;
                }
                if(!peer.Equals(remote))continue;
                var result=Read<Reply>(incoming,n,key);
                if(result==null || result.nonce!=request.nonce)continue;
                if(result.status==Reply.Ok && (result.snapshot==null || result.snapshot.Leader ||
                    !result.snapshot.Valid() || request.operation==Request.Sync && result.snapshot.id!=request.guild))continue;
                if(result.status==Reply.Left && request.operation!=Request.Leave)continue;
                var callback=complete;
                Close();
                callback?.Invoke(result);
                return;
            }
        }
        catch(SocketException e)
        {
            if(e.SocketErrorCode!=SocketError.WouldBlock && e.SocketErrorCode!=SocketError.MessageSize)Fail();
        }
    }
    void Fail(){var callback=failed;Close();callback?.Invoke();}
    void OnApplicationPause(bool paused){if(paused && Open)Fail();}
    void OnDisable()=>Close();
    internal void Close()
    {
        channel?.Dispose();
        channel=null;complete=null;updateRoster=failed=null;
        roster=null;request=null;remote=null;key=outgoing=null;
    }
}
}

