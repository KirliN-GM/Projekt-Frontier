# Run on Windows with PowerShell 7 and the SAPI Microsoft Zira desktop voice.
# Rebuild from the game's own lines. No network, microphone or speaker output.
# -VerifyOnly checks the saved banks without needing SAPI.
[CmdletBinding()]
param([switch]$VerifyOnly, [switch]$VoyageOnly)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$assets=Join-Path $root 'Content\FrontierData'
$story=[IO.File]::ReadAllText((Join-Path $root 'Source\Frontier\FrontierStory.h'))
$lines=[regex]::Matches($story,'LINE\("([^"\\]*)","(?:\\.|[^"\\])*","((?:\\.|[^"\\])*)"\)')
$maps=([IO.File]::ReadAllText((Join-Path $assets 'Campaign.json')) | ConvertFrom-Json).maps
if ($lines.Count -ne (4*$maps.Count) -or $maps.Count -ne 21) { throw 'Expected 4 scripted lines for each of 21 chapters.' }
if (-not ('FrontierEnglishPcm' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.IO;
public static class FrontierEnglishPcm
{
    // SAPI writes a RIFF file. Skip chunks by size, including any padding.
    public static byte[] ReadWave(string path)
    {
        using (var stream = File.OpenRead(path))
        using (var r = new BinaryReader(stream))
        {
            if (r.ReadUInt32()!=0x46464952 || r.ReadUInt32()!=stream.Length-8 || r.ReadUInt32()!=0x45564157)
                throw new InvalidDataException("Expected RIFF/WAVE from SAPI");
            bool pcm=false;
            while (stream.Position+8<=stream.Length)
            {
                uint tag=r.ReadUInt32(), length=r.ReadUInt32();
                long end=stream.Position+length;
                if (end>stream.Length) throw new InvalidDataException("Truncated wave chunk");
                if (tag==0x20746d66)
                    pcm=length>=16 && r.ReadUInt16()==1 && r.ReadUInt16()==1 && r.ReadUInt32()==22050 &&
                        r.ReadUInt32()==44100 && r.ReadUInt16()==2 && r.ReadUInt16()==16;
                if (tag==0x61746164 && pcm && length>0 && length%2==0)
                {
                    if (length>44100*60) throw new InvalidDataException("Unexpected voice line length");
                    var data=r.ReadBytes((int)length);
                    int left=0, right=data.Length;
                    while (left<right && Math.Abs((int)BitConverter.ToInt16(data,left))<50) left+=2;
                    while (right>left && Math.Abs((int)BitConverter.ToInt16(data,right-2))<50) right-=2;
                    if (left==right) throw new InvalidDataException("Silent SAPI response");
                    // Retain a short lead-in and tail for natural word boundaries.
                    left=Math.Max(0,left-3088); right=Math.Min(right+6174,data.Length);
                    byte[] trimmed=new byte[right-left];
                    Buffer.BlockCopy(data,left,trimmed,0,trimmed.Length);
                    return trimmed;
                }
                stream.Position=end+(length&1);
            }
            throw new InvalidDataException("Expected 22050 Hz mono PCM16");
        }
    }

    public static double Check(byte[] pcm)
    {
        if (pcm.Length<22050 || pcm.Length>44100*9 || pcm.Length%2!=0)
            throw new InvalidDataException("Voice must be 0.5 to 9 seconds of mono PCM16");
        double squares=0;
        int active=0, clipped=0;
        for (int i=0;i<pcm.Length;i+=2)
        {
            int v=BitConverter.ToInt16(pcm,i);
            squares+=(double)v*v;
            if (Math.Abs(v)>200) ++active;
            if (Math.Abs(v)>=32767) ++clipped;
        }
        double rms=Math.Sqrt(squares*2/pcm.Length);
        if (rms<250 || active<pcm.Length/20 || clipped>pcm.Length/2000)
            throw new InvalidDataException("Voice has excessive silence or clipping");
        return rms;
    }
}
'@
}

function New-FrontierRadioLine([string]$Text,[int]$Rate,[double]$MaxSeconds) {
    # Never truncate a word. Increase the speaking rate for longer messages
    # until the complete recording fits the on-screen time of this cue.
    for ($pace=$Rate; $pace -le 7; ++$pace) {
        $audio=New-Object -ComObject SAPI.SpFileStream
        try {
            $audio.Format.Type=22
            $audio.Open($wave,3,$false)
            try {
                $voice.AudioOutputStream=$audio
                $voice.Rate=$pace
                [void]$voice.Speak($Text,0)
            } finally { $audio.Close() }
        } finally { [void][Runtime.InteropServices.Marshal]::FinalReleaseComObject($audio) }
        [byte[]]$pcm=[FrontierEnglishPcm]::ReadWave($wave)
        if ($pcm.Length -le 44100*$MaxSeconds) {
            [void][FrontierEnglishPcm]::Check($pcm)
            return ,$pcm
        }
    }
    throw "Speech too long at the permitted speaking rates. $Text"
}

$wave=Join-Path ([IO.Path]::GetTempPath()) ('FrontierEN-'+[guid]::NewGuid().ToString('N')+'.wav')
$voice=$null
$token=$null
$total=0
$duration=0.0
$peakSeconds=0.0
$floorRms=[double]::MaxValue
$limits=@(5.25,4.7,8.0,6.5,3.8,6.0)
try {
    if (-not $VerifyOnly) {
        $token=New-Object -ComObject SAPI.SpObjectToken
        $token.SetId('HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Speech\Voices\Tokens\TTS_MS_EN-US_ZIRA_11.0')
        $voice=New-Object -ComObject SAPI.SpVoice
        $voice.Voice=$token
        $voice.Volume=93
    }
    foreach ($map in $maps) {
        $id=[int]$map.id
        if ($id -lt 1 -or $id -gt $maps.Count -or $maps[$id-1].id -ne $id) { throw "Campaign order mismatch on $id" }
        $offer=$map.sideMissions[$map.initialSideMission]
        if ($offer.id -ne $map.initialSideMission -or -not $map.bossEN) { throw "Incomplete campaign map $id" }
        $i=4*($id-1)
        $request=[string]$offer.requestEN
        if ([string]::IsNullOrWhiteSpace($request) -ne ($id -lt 4)) {
            throw "Expected a radio request only on campaign maps 4 to 21. Check map $id."
        }
        $chapter=@($lines[$i],$lines[$i+1],$lines[$i+2],$lines[$i+3])
        $spoken=@(
            [regex]::Unescape($chapter[0].Groups[2].Value)
            [regex]::Unescape($chapter[1].Groups[2].Value)
            $request
            [regex]::Unescape($chapter[2].Groups[2].Value)
            ($map.bossEN+' on my scope. Keep the pad clear.')
            [regex]::Unescape($chapter[3].Groups[2].Value)
        )
        $rates=@(0,2,0,0,2,0)
        $scriptSlots=@(0,1,-1,2,-1,3)
        foreach ($j in @(0,3,5)) {
            $speaker=$chapter[$scriptSlots[$j]].Groups[1].Value
            if ($speaker -eq 'ARES') { $rates[$j]=1 }
            if ($speaker -eq 'Kestrel 07') { $rates[$j]=2 }
        }
        $name='RadioEN{0:D2}.bin' -f $id
        $file=Join-Path $assets $name
        if (-not $VerifyOnly -and (!$VoyageOnly -or $id -ge 17)) {
            $buffer=New-Object IO.MemoryStream
            $writer=New-Object IO.BinaryWriter($buffer)
            try {
                $writer.Write([Text.Encoding]::ASCII.GetBytes('FEN1'))
                for ($line=0;$line -lt 6;++$line) {
                    if ([string]::IsNullOrWhiteSpace($spoken[$line])) {
                        if ($line -ne 2) { throw "Missing line $id/$line" }
                        $writer.Write([uint32]0)
                        continue
                    }
                    [byte[]]$recording=New-FrontierRadioLine $spoken[$line] $rates[$line] $limits[$line]
                    $writer.Write([uint32]$recording.Length)
                    $writer.Write($recording)
                }
                $writer.Flush()
                [IO.File]::WriteAllBytes($file,$buffer.ToArray())
            } finally { $writer.Dispose(); $buffer.Dispose() }
        }

        # Read back from disk, including all zero-length optional slots.
        $reader=[IO.BinaryReader]::new([IO.File]::OpenRead($file))
        $times=@()
        try {
            if ($reader.ReadUInt32() -ne 0x314E4546) { throw "Bad FEN1 header in $name" }
            for ($line=0;$line -lt 6;++$line) {
                $size=$reader.ReadUInt32()
                if ($size -gt 44100*$limits[$line]) { throw "Oversize line $name/$line" }
                if ($line -eq 2 -and [string]::IsNullOrWhiteSpace($request)) {
                    if ($size -ne 0) { throw "Unexpected request in $name" }
                    $times+='--'
                    continue
                }
                $clip=$reader.ReadBytes($size)
                if ($clip.Length -ne $size) { throw "Truncated line $name/$line" }
                $floorRms=[Math]::Min($floorRms,[FrontierEnglishPcm]::Check($clip))
                $seconds=$size/44100.0
                $times+=('{0:N2}' -f $seconds)
                $duration+=$seconds
                $peakSeconds=[Math]::Max($peakSeconds,$seconds)
                ++$total
            }
            if ($reader.BaseStream.Position -ne $reader.BaseStream.Length) { throw "Extra data in $name" }
        } finally { $reader.Dispose() }
        Write-Output "$name  $($times -join '  ')"
    }
    Write-Output ('PASS 21 FEN1 banks, {0} voiced cues, {1:N1} s total, longest {2:N2} s, minimum RMS {3:N0}' -f $total,$duration,$peakSeconds,$floorRms)
} finally {
    if ($voice) { [void][Runtime.InteropServices.Marshal]::FinalReleaseComObject($voice) }
    if ($token) { [void][Runtime.InteropServices.Marshal]::FinalReleaseComObject($token) }
    if ([IO.File]::Exists($wave)) { Remove-Item -LiteralPath $wave }
}
