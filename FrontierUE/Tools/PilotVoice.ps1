# Windows + installed SAPI voices. -VerifyOnly parses the banks on any PowerShell 7 host.
# Audio never goes to the speaker. Only final signed PCM and UTF-8 captions are saved.
[CmdletBinding()]
param([switch]$VerifyOnly)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$assets=Join-Path $root 'Content\FrontierData'
$utf8=[Text.UTF8Encoding]::new($false,$true)
$scriptLines=[IO.File]::ReadAllText("$PSScriptRoot/PilotVoice.json",$utf8)|ConvertFrom-Json
$roles=@('Scout','Assault','Medic','Technician','Titan','Breacher')
$actions=@('power','reload','kill','dodge','hurt','fire')
if ($scriptLines.Count -ne 6) { throw 'Expected six pilot classes' }
if (-not ('FrontierPilotPcm' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.IO;
public static class FrontierPilotPcm
{
    const int Rate=22050;
    // Keep room for leading consonants. Resample before shaping the helmet voice.
    public static byte[] Render(byte[] raw, int style, bool english)
    {
        if (raw.Length==0 || raw.Length%2!=0 || raw.Length>Rate*16) throw new InvalidDataException("Raw line length");
        int a=0, b=raw.Length/2;
        while(a<b && Math.Abs((int)BitConverter.ToInt16(raw,a*2))<65) a++;
        while(b>a && Math.Abs((int)BitConverter.ToInt16(raw,(b-1)*2))<65) b--;
        if (a==b) throw new InvalidDataException("Silent SAPI line");
        a=Math.Max(0,a-880); b=Math.Min(raw.Length/2,b+2000);
        double speed=style==1?(english?.845:.97):style==2?1.055:1.0;
        int n=(int)Math.Floor((b-a-1)/speed);
        double[] mix=new double[n];
        double high=style==2?310:style==1?85:110, low=style==2?3500:style==1?4800:6800;
        double hp=1-Math.Exp(-2*Math.PI*high/Rate), lp=1-Math.Exp(-2*Math.PI*low/Rate);
        double bass=0, filtered=0, power=0;
        for(int i=0;i<n;++i)
        {
            double pos=a+i*speed;
            int k=(int)pos;
            double v0=BitConverter.ToInt16(raw,k*2), v1=BitConverter.ToInt16(raw,k*2+2);
            double sample=v0+(v1-v0)*(pos-k);
            bass+=hp*(sample-bass);
            filtered+=lp*(sample-bass-filtered);
            double dry=filtered;
            if(style==2)
            {
                dry*=.93+.07*Math.Cos(2*Math.PI*49*i/Rate);
                if(i>=509) dry+=.19*mix[i-509];
                if(i>=1279) dry+=.11*mix[i-1279];
            }
            mix[i]=dry;
            power+=dry*dry;
        }
        double gain=3550/Math.Max(1,Math.Sqrt(power/n));
        byte[] pcm=new byte[2*n];
        for (int i=0;i<n;i++)
        {
            double ramp=Math.Min(1,Math.Min(i,n-1-i)/120.0);
            short v=(short)Math.Round(ramp*28400*Math.Tanh(gain*mix[i]/28400));
            pcm[i*2]=(byte)(v&255); pcm[i*2+1]=(byte)(v>>8);
        }
        return pcm;
    }
    public static double Check(byte[] pcm)
    {
        if(pcm.Length<Rate/2 || pcm.Length>Rate*8 || pcm.Length%2!=0)
            throw new InvalidDataException("Line must contain 0.25 to 4 seconds of mono PCM16");
        int active=0, peak=0;
        double sum=0;
        for(int i=0;i<pcm.Length;i+=2)
        {
            int v=Math.Abs((int)BitConverter.ToInt16(pcm,i));
            if(v>220) ++active;
            peak=Math.Max(peak,v);
            sum+=(double)v*v;
        }
        double rms=Math.Sqrt(sum*2/pcm.Length);
        if(peak>30000 || rms<1600 || rms>5000 || active<pcm.Length/16)
            throw new InvalidDataException("Quiet, clipped, or unexpectedly loud speech");
        return rms;
    }
}
'@
}

function New-FrontierPilotLine([string]$text, [int]$variant, [bool]$english) {
    $id=if ($english) {'Speech\Voices\Tokens\TTS_MS_EN-US_ZIRA_11.0'}
        elseif ($variant -eq 1) {'Speech_OneCore\Voices\Tokens\MSTTS_V110_plPL_AdamM'}
        else {'Speech\Voices\Tokens\TTS_MS_PL-PL_PAULINA_11.0'}
    $token=New-Object -ComObject SAPI.SpObjectToken
    try {
        $token.SetId("HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\$id")
        $voice.Voice=$token
        if ($voice.Voice.Id -ne $token.Id) { throw "Voice not selected: $id" }
        $rate=if ($variant -eq 1 -and $english) {2} elseif ($variant -eq 2) {0} else {1}
        for (; $rate -le 5; ++$rate) {
            $audio=New-Object -ComObject SAPI.SpMemoryStream
            try {
                $audio.Format.Type=22
                $voice.AudioOutputStream=$audio
                $voice.Rate=$rate
                [void]$voice.Speak($text,0)
                if ($audio.Format.Type -ne 22) { throw 'Expected PCM16 mono 22050 Hz' }
                [byte[]]$clip=[FrontierPilotPcm]::Render($audio.GetData(),$variant,$english)
                if ($clip.Length -le 44100*3.4) {
                    [void][FrontierPilotPcm]::Check($clip)
                    return ,$clip
                }
            } finally { [void][Runtime.InteropServices.Marshal]::FinalReleaseComObject($audio) }
        }
        throw "Speech too long: $text"
    } finally { [void][Runtime.InteropServices.Marshal]::FinalReleaseComObject($token) }
}

$voice=$null
$duration=0.0
$longest=0.0
$shortest=[double]::MaxValue
$minRms=[double]::MaxValue
$hashes=[Collections.Generic.HashSet[string]]::new()
$captions=[Collections.Generic.HashSet[string]]::new()
$sha=[Security.Cryptography.SHA256]::Create()
try {
    if (!$VerifyOnly) {
        $voice=New-Object -ComObject SAPI.SpVoice
        $voice.Volume=93
    }
    for ($class=0; $class -lt $roles.Count; ++$class) {
        $role=$scriptLines[$class]
        if ($role.role -cne $roles[$class]) { throw "Unexpected role at $class" }
        for ($en=0; $en -le 1; ++$en) {
            $lang=@('PL','EN')[$en]
            $name="Pilot$lang$class.bin"
            $file=Join-Path $assets $name
            $lines=@(foreach($action in $actions) {
                if ($role.$action.Count -ne 2) { throw "Need two variants for $action in $name" }
                foreach ($pair in $role.$action) {
                    if ($pair.Count -ne 2) { throw 'Each line needs PL and EN' }
                    $caption=[string]$pair[$en]
                    if (!$caption.Trim() -or $caption.Length -gt 45 -or $caption -match '[\x00-\x1f\ufffd]' -or !$captions.Add($caption)) {
                        throw "Invalid or duplicate line: $caption"
                    }
                    $caption
                }
            })
            # Breacher is recorded separately and packaged by PackBreacher.cjs.
            if (!$VerifyOnly -and $class -lt 5) {
                $buffer=[IO.MemoryStream]::new()
                $writer=[IO.BinaryWriter]::new($buffer)
                try {
                    $writer.Write([Text.Encoding]::ASCII.GetBytes('PVA1'))
                    $writer.Write([byte[]]@($class,$en,3,12))
                    foreach ($line in $lines) {
                        [byte[]]$encoded=$utf8.GetBytes($line)
                        $writer.Write([uint16]$encoded.Length)
                        $writer.Write($encoded)
                        for ($variant=0; $variant -lt 3; ++$variant) {
                            [byte[]]$pcm=New-FrontierPilotLine $line $variant ([bool]$en)
                            $writer.Write([uint32]$pcm.Length)
                            $writer.Write($pcm)
                        }
                    }
                    $writer.Flush()
                    [IO.File]::WriteAllBytes($file,$buffer.ToArray())
                } finally { $writer.Dispose();$buffer.Dispose() }
            }
            $reader=[IO.BinaryReader]::new([IO.File]::OpenRead($file))
            try {
                if ($reader.ReadUInt32() -ne 0x31415650 -or $reader.ReadByte() -ne $class -or
                    $reader.ReadByte() -ne $en -or $reader.ReadByte() -ne 3 -or $reader.ReadByte() -ne 12) { throw "Header mismatch: $name" }
                foreach ($line in $lines) {
                    $n=$reader.ReadUInt16()
                    if ($n -lt 1 -or $n -gt 180 -or $utf8.GetString($reader.ReadBytes($n)) -cne $line) { throw "Caption mismatch: $name" }
                    for ($variant=0;$variant -lt 3;++$variant) {
                        $n=$reader.ReadUInt32()
                        if ($n -gt 176400) { throw "Invalid size in $name" }
                        [byte[]]$pcm=$reader.ReadBytes($n)
                        if ($pcm.Length -ne $n -or !$hashes.Add([Convert]::ToBase64String($sha.ComputeHash($pcm)))) {
                            throw "Truncated or duplicate line: $name / $line / $variant"
                        }
                        $minRms=[Math]::Min($minRms,[FrontierPilotPcm]::Check($pcm))
                        $duration+=$n/44100.0
                        $shortest=[Math]::Min($shortest,$n/44100.0)
                        $longest=[Math]::Max($longest,$n/44100.0)
                    }
                }
                if ($reader.BaseStream.Position -ne $reader.BaseStream.Length) { throw "Trailing data in $name" }
                Write-Output "$name OK, 12 captions, 36 voices"
            } finally { $reader.Dispose() }
        }
    }
    if ($hashes.Count -ne 432 -or $captions.Count -ne 144) { throw 'Unexpected bank count' }
    Write-Output ('PASS 12 PVA1 banks. 432 unique clips in {0:N1}s, min {1:N2}s, max {2:N2}s, min RMS {3:N0}' -f $duration,$shortest,$longest,$minRms)
} finally {
    if ($voice) { [void][Runtime.InteropServices.Marshal]::FinalReleaseComObject($voice) }
    $sha.Dispose()
}
