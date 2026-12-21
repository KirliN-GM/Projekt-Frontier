namespace Frontier.Campaign
{
using UnityEngine;
using Noise = FieldAudio.Noise;

// Original mono PCM. Bake only the current world's sounds at deployment,
// independent of the campaign, loot and combat random streams.
internal static class FieldTones
{
    const int Rate=16000;
    const float Step=2*Mathf.PI/Rate;

    static AudioClip Clip(string label,float[] samples)
    {
        float peak=.001f;
        foreach(float x in samples)peak=Mathf.Max(peak,Mathf.Abs(x));
        float gain=.79f/peak;
        for(int i=0;i<samples.Length;i++)samples[i]*=gain;
        var clip=AudioClip.Create(label,samples.Length,1,Rate,false);
        clip.SetData(samples,0);
        return clip;
    }

    internal static AudioClip Room(int map)
    {
        // Motor fundamental, air brightness and resonant contribution.
        var (hz,air,resonance)=map switch {
            2=>(0f,.26f,0f),        // loose grit
            3=>(74f,.52f,.075f),    // water and pumps
            4=>(131f,.19f,.03f),    // elevated transit
            5=>(0f,.43f,0f),        // foliage
            6=>(372f,.11f,.022f),   // wind over ice
            7=>(57f,.36f,.118f),    // furnace draught
            8=>(91f,.085f,.124f),   // hull vibration
            9=>(214f,.075f,.038f),  // resonant cavern
            10=>(137f,.15f,.168f),  // alien field
            11=>(0f,.165f,0f),      // wind in ruins
            12=>(198f,.295f,.078f), // cooling fans
            16=>(62f,.24f,.049f),   // transformer hum
            15=>(89f,.21f,.056f),   // low compressor and wind
            14=>(123f,.13f,.069f),  // neon transformer hum
            13=>(82f,.24f,.146f),   // extractors
            _=>(108f,.175f,.1f)     // ship power
        };
        const int length=Rate*5, overlap=Rate/3;
        var samples=new float[length];
        var random=new System.Random(1351+map);
        float lo=0,mid=0;
        for(int i=0;i<length+overlap;i++)
        {
            float n=(float)random.NextDouble()*2-1;
            lo+=.045f*(n-lo);
            mid+=air*(n-mid);
            float swell=.77f+.23f*Mathf.Sin(i*Step*.39f+map);
            float sample=swell*(lo+.38f*mid);
            if(resonance>0)
                sample+=resonance*(Mathf.Sin(i*Step*hz)+.58f*swell*Mathf.Sin(i*Step*(hz*2+.72f)));
            if(i<length)samples[i]=sample;
            else samples[i-length]=Mathf.Lerp(sample,samples[i-length],(i-length)/(float)overlap);
        }
        return Clip("Air / "+MissionTravel.Name(map),samples);
    }

    internal static AudioClip Signal(int map,Noise cue)
    {
        var samples=new float[Rate*3/2];
        var random=new System.Random(2811+map*43+(int)cue);

        // A gliding resonant partial with a shaped breath/noise component.
        void Note(float start,float span,float from,float to,float level,float rise=.008f,float breath=0)
        {
            int begin=(int)(start*Rate),count=(int)(span*Rate);
            float phase=0,filtered=0;
            for(int i=0;i<count && i+begin<samples.Length;i++)
            {
                float t=(float)i/count;
                phase+=Step*Mathf.Lerp(from,to,t);
                float body=Mathf.Sin(phase);
                if(breath>0)
                {
                    filtered+=.38f*((float)random.NextDouble()*2-1-filtered);
                    body=Mathf.Lerp(body,filtered*1.6f,breath);
                }
                float attack=Mathf.Min(1f,i/(rise*Rate));
                samples[begin+i]+=level*attack*(1-t)*(1-t)*body;
            }
        }
        void Strike(float t,float hz,float level)
        {
            Note(t,.088f,hz,63,level,.001f,.76f);
            Note(t,.31f,hz,hz*.97f,.46f*level,.002f);
            Note(t,.21f,hz*2.83f,hz*2.81f,.18f*level,.002f);
        }
        switch(cue)
        {
            case Noise.Press:
                Note(0,.45f,165,42,.83f,.002f,.27f);
                Strike(.003f,347,.78f);
                Strike(.048f,607,.42f);
                Note(.14f,.63f,146,224,.37f,.06f,.94f);
                break;
            case Noise.Alarm:
                for(int i=0;i<2;i++)
                {
                    Note(i*.4f,.42f,512,743,.46f,.085f);
                    Note(i*.4f,.37f,1024,1486,.15f,.09f);
                }
                break;
            case Noise.Conveyor:
                Note(0,1.35f,164,151,.36f,.17f,.75f);
                for(int i=0;i<7;i++)Strike(.173f*i,391+19*(i%2),.42f-i*.036f);
                break;
            case Noise.Furnace:
                Note(0,1.43f,102,218,.65f,.24f,.64f);
                Note(.04f,1.21f,309,664,.18f,.28f);
                Note(.34f,.93f,731,487,.32f,.11f,.94f);
                break;
            default:
                switch(map)
                {
                    case 2: // grit skipping across sand
                        Note(0,1.37f,371,125,.53f,.36f,.98f);
                        for(int i=0;i<10;i++)Note(.053f*i,.093f,412+99*i,232,.16f,.003f,.85f);
                        break;
                    case 3: // water drops and short pipe reflections
                    case 9:
                        for(int i=0;i<3;i++)
                        {
                            float t=i*.298f;
                            float root=(map==3?482:823)+i*118;
                            Note(t,.13f,root,root*2.3f,.46f,.003f);
                            Note(t+.066f,.42f,root*1.35f,root*1.38f,map==9?.21f:.081f,.024f);
                        }
                        break;
                    case 4: // passing shuttle
                        Note(0,1.48f,404,138,.68f,.41f,.84f);
                        Note(.06f,1.3f,812,282,.11f,.39f);
                        break;
                    case 5: // nesting calls
                        Note(0,.233f,1083,1920,.3f,.036f,.1f);
                        Note(.19f,.29f,1754,1021,.22f,.065f);
                        Note(.62f,.34f,1282,1949,.14f,.045f);
                        break;
                    case 6: // ice cracking under tension
                        Note(0,.99f,102,216,.51f,.21f,.54f);
                        Strike(.27f,1191,.7f);
                        Note(.29f,.92f,717,148,.33f,.012f,.28f);
                        break;
                    case 7: // gas eruption
                        Note(0,1.36f,132,51,.77f,.045f,.68f);
                        Note(.15f,.65f,451,113,.38f,.017f,.94f);
                        break;
                    case 8: // hull flex
                        Note(0,1.35f,158,88,.58f,.216f,.1f);
                        Note(.13f,.784f,402,391,.19f,.114f);
                        Strike(.39f,683,.43f);
                        break;
                    case 10: // core pulse
                        for(int i=0;i<3;i++)Note(.143f*i,.97f,154*(i+1),161*(i+1),.43f,.123f);
                        break;
                    case 11: // loose scrap rolling
                        for(int i=0;i<6;i++)Strike(.061f*i+.015f*i*i,754-i*63,.52f-i*.069f);
                        break;
                    case 12: // laboratory telemetry
                        Note(0,.19f,868,869,.37f,.016f);
                        Note(.22f,.38f,694,697,.29f,.015f);
                        Note(.12f,.85f,235,116,.26f,.16f,.72f);
                        break;
                    case 16: // breech slides home, then the cartridge hits steel
                        Note(0,.35f,512,77,.46f,.19f,.81f);
                        Note(.26f,.13f,392,121,.34f);
                        Note(.83f,.22f,1352,1129,.13f);
                        Note(1.02f,.11f,1352,1129,.08f);
                        break;
                    case 15: // cryopod telemetry in the compressor's pressure release
                        Note(0,1.3f,290,103,.42f,.29f,.85f);
                        Note(.41f,.12f,884,880,.13f);
                        Note(.67f,.21f,662,660,.11f);
                        break;
                    case 14: // distant electric tram and three pedestrian crossing chimes
                        Note(0,1.42f,397,106,.35f,.29f,.81f);
                        for(int i=0;i<3;i++){
                            float start=.16f+i*.29f;
                            float f=i==1?740:988;
                            Note(start,.19f,f,f-4,.16f);
                            Note(start,.38f,2*f,1.97f*f,.053f,.02f);
                        }
                        break;
                    case 13: // spot welding
                        for(int i=0;i<4;i++)Note(.152f*i,.121f,1572,527,.44f,.003f,.94f);
                        Strike(.71f,483,.39f);
                        break;
                    default: // pressure valve
                        Strike(0,413,.42f);
                        Note(.04f,.93f,603,397,.49f,.077f,.92f);
                        Strike(.6f,334,.23f);
                        break;
                }
                break;
        }
        // Short reflections, with a longer tail in caverns and the steel bays.
        int delay=Rate*(map==9?92:CampaignRules.Indoor(map)?49:21)/1000;
        for(int i=delay;i<samples.Length;i++)samples[i]+=.2f*samples[i-delay];
        return Clip("Environment / "+cue,samples);
    }
}
}
