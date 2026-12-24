#requires -Version 7.2
# Offline mastering of existing PVA1 mono PCM16 banks. Pass two distinct
# FrontierData directories. No playback, speech API, resampling or text edits.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Source,
    [Parameter(Mandatory)][string]$Target,
    [switch]$MeasureOnly
)
$ErrorActionPreference='Stop'
function Get-PilotDirectory([string]$Path) {
    $item=Get-Item -LiteralPath $Path
    if (!$item.PSIsContainer) { throw "Expected a directory at $Path" }
    for ($dir=$item; $null -ne $dir; $dir=$dir.Parent) {
        if ($dir.LinkType) { throw "Use the physical path instead of a linked directory at $dir" }
    }
    [IO.Path]::TrimEndingDirectorySeparator($item.FullName)
}
$src=Get-PilotDirectory $Source
$dst=Get-PilotDirectory $Target
if ($src -eq $dst) {
    throw 'Supply separate existing source and target directories'
}

if (!('FrontierPilotMaster' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.IO;

public sealed class FrontierPilotMaster
{
    const int Rate=22050;
    const int Window=Rate/50; // 20 ms
    const int PeakLimit=24500;
    const double TargetRms=3900;
    public int Lines, PeakIn, PeakOut;
    public double SecondsIn, SecondsOut;
    public double MinIn=32768, MaxIn, MinOut=32768, MaxOut;

    // RBJ biquad. With no gain this is a high pass, otherwise a peaking EQ.
    static double[] Filter(double[] x, double hz, double q, double db=0)
    {
        double w=2*Math.PI*hz/Rate, c=Math.Cos(w), alpha=Math.Sin(w)/(2*q);
        double a=Math.Pow(10,db/40), d=1+alpha/a;
        double b0=db==0 ? (1+c)/2 : 1+alpha*a;
        double b1=db==0 ? -1-c : -2*c;
        double b2=db==0 ? b0 : 1-alpha*a;
        double a1=-2*c, a2=1-alpha/a;
        var y=new double[x.Length];
        double s=0,t=0;
        for(int i=0;i<x.Length;i++)
        {
            y[i]=(b0*x[i]+s)/d;
            s=b1*x[i]-a1*y[i]+t;
            t=b2*x[i]-a2*y[i];
        }
        return y;
    }

    static double ActiveRms(double[] x)
    {
        int samples=0;
        double sum=0;
        for(int begin=0;begin<x.Length;begin+=Window)
        {
            int end=Math.Min(begin+Window,x.Length);
            double p=0;
            for(int i=begin;i<end;i++)p+=x[i]*x[i];
            if(p>(end-begin)*500.0*500.0){sum+=p;samples+=end-begin;}
        }
        if(samples<x.Length/8)throw new InvalidDataException("Too little active speech");
        return Math.Sqrt(sum/samples);
    }

    static double Follow(double x,double state,double attack,double release)
    {
        return state+(x-state)*(x>state?attack:release);
    }
    static double Coef(double ms){return 1-Math.Exp(-1000/(Rate*ms));}

    public byte[] Process(byte[] pcm,int variant)
    {
        if(pcm.Length<Rate/2 || pcm.Length>Rate*8 || (pcm.Length&1)!=0)
            throw new InvalidDataException("Expected 0.25 to 4 seconds of PCM16");
        int count=pcm.Length/2;
        var raw=new double[count];
        for(int i=0;i<count;i++)
        {
            raw[i]=BitConverter.ToInt16(pcm,2*i);
            PeakIn=Math.Max(PeakIn,(int)Math.Abs(raw[i]));
        }
        double before=ActiveRms(raw);
        MinIn=Math.Min(MinIn,before); MaxIn=Math.Max(MaxIn,before);

        // Only shorten nearly silent ends below -68 dBFS. Never gate inside
        // a phrase. Leave 18/45 ms for consonants and preserve the radio tail.
        int start=0, stop=count;
        while(start<stop && Math.Abs(raw[start])<12)start++;
        while(stop>start && Math.Abs(raw[stop-1])<12)stop--;
        start=Math.Max(0,start-Rate*18/1000); stop=Math.Min(count,stop+Rate*45/1000);
        int n=stop-start;
        if(n<Rate/4)throw new InvalidDataException("Trimmed line is too short");
        var x=new double[n];
        Array.Copy(raw,start,x,0,n);
        bool radio=variant==2;
        x=Filter(x,56,.707);
        x=Filter(x,300,.9,radio?-.5:variant==1?-1.4:-1.0);
        x=Filter(x,2350,.85,radio?.6:1.45);

        // Limit the bell cut to 2.5 dB. Blend only while the upper band
        // dominates audible speech, keeping quieter consonants intelligible.
        var high=Filter(x,radio?3400:4100,.707);
        var deessed=Filter(x,radio?4500:5500,.85,-2.5);
        double level=0, treble=0, mix=0, reduction=0, power=0, peak=0;
        double detect=Coef(4), fast=Coef(2), slow=Coef(35);
        double attack=Coef(8), release=Coef(85), avg=Coef(16);
        for(int i=0;i<n;i++)
        {
            level+=detect*(x[i]*x[i]-level);
            treble+=detect*(high[i]*high[i]-treble);
            double ratio=treble/(level+400*400);
            mix=Follow(Math.Clamp((ratio-.12)/.28,0,1),mix,fast,slow);
            x[i]+=mix*(deessed[i]-x[i]);
            // Soft compression above 4400 RMS. Preserve pauses and never
            // amplify low-level material independently of the rest of a line.
            power+=avg*(x[i]*x[i]-power);
            double cut=power>4400.0*4400 ? 1-Math.Pow(power/(4400.0*4400),-.16) : 0;
            reduction=Follow(cut,reduction,attack,release);
            double edge=Math.Min(i,n-1-i)/(Rate*.004);
            x[i]*=(1-reduction)*Math.Min(1,edge);
            peak=Math.Max(peak,Math.Abs(x[i]));
        }
        // One constant gain per clip, bounded by the maximum sample. No clipping.
        double scale=Math.Min(TargetRms/ActiveRms(x),PeakLimit/peak);
        var output=new byte[2*n];
        for(int i=0;i<n;i++)
        {
            int sample=checked((short)Math.Round(x[i]*scale));
            PeakOut=Math.Max(PeakOut,Math.Abs(sample));
            output[2*i]=(byte)sample;
            output[2*i+1]=(byte)(sample>>8);
            x[i]=sample;
        }
        double after=ActiveRms(x);
        MinOut=Math.Min(MinOut,after); MaxOut=Math.Max(MaxOut,after);
        if(PeakOut>PeakLimit || after<3000 || after>4300)
            throw new InvalidDataException("Mastered clip outside level limits");
        Lines++; SecondsIn+=(double)count/Rate; SecondsOut+=(double)n/Rate;
        return output;
    }
}
'@
}
$master=[FrontierPilotMaster]::new()
$pending=@{}
$utf8=[Text.UTF8Encoding]::new($false,$true)
foreach ($role in 0..4) {
    foreach ($en in 0..1) {
        $name='Pilot{0}{1}.bin' -f @('PL','EN')[$en],$role
        $inputPath=Join-Path $src $name
        $outPath=Join-Path $dst $name
        $reader=[IO.BinaryReader]::new([IO.File]::OpenRead($inputPath))
        $buf=[IO.MemoryStream]::new()
        $writer=[IO.BinaryWriter]::new($buf)
        try {
            [byte[]]$header=$reader.ReadBytes(8)
            if ($header.Length -ne 8 -or [BitConverter]::ToUInt32($header,0) -ne 0x31415650 -or
                $header[4] -ne $role -or $header[5] -ne $en -or $header[6] -ne 3 -or $header[7] -ne 12) {
                throw "Invalid PVA1 header in $name"
            }
            $writer.Write($header)
            foreach ($line in 0..11) {
                $length=$reader.ReadUInt16()
                if ($length -lt 1 -or $length -gt 180) { throw "Invalid caption size in $name" }
                [byte[]]$caption=$reader.ReadBytes($length)
                if (!$utf8.GetString($caption).Trim()) { throw "Empty caption in $name" }
                $writer.Write($length)
                $writer.Write($caption)
                foreach ($variant in 0..2) {
                    $size=$reader.ReadUInt32()
                    if ($size -gt 176400) { throw "Invalid clip size in $name" }
                    [byte[]]$clip=$reader.ReadBytes($size)
                    if ($size -ne $clip.Length) { throw "Short read in $name" }
                    [byte[]]$output=$master.Process($clip,$variant)
                    $writer.Write([uint32]$output.Length)
                    $writer.Write($output)
                }
            }
            if ($reader.BaseStream.Position -ne $reader.BaseStream.Length) {throw "Trailing data in $name"}
            $writer.Flush()
            $bytes=$buf.ToArray()
            if ([IO.File]::Exists($outPath)) {
                $old=(Get-FileHash -LiteralPath $outPath).Hash
                $new=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes))
                if ($old -ne $new -and $old -ne (Get-FileHash -LiteralPath $inputPath).Hash) {
                    throw "Unrelated destination file, refusing to replace $outPath"
                }
            }
            $pending[$outPath]=$bytes
        } finally { $reader.Dispose(); $writer.Dispose(); $buf.Dispose() }
    }
}
if ($master.Lines -ne 360 -or $pending.Count -ne 10) { throw 'Incomplete PVA1 set' }
if (!$MeasureOnly) {
    foreach ($path in $pending.Keys) {
        $tmp="$path.$([Guid]::NewGuid()).tmp"
        try {
            [IO.File]::WriteAllBytes($tmp,$pending[$path])
            [IO.File]::Move($tmp,$path,$true)
        } finally { if ([IO.File]::Exists($tmp)) { [IO.File]::Delete($tmp) } }
    }
}
$master | Select-Object Lines,SecondsIn,SecondsOut,PeakIn,PeakOut,MinIn,MaxIn,MinOut,MaxOut
