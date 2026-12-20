namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// Aerial illustration for the chart and the landing card. The existing atlas
// is a fixed 2x5 grid. Build a single additional tile on first use and drop
// its CPU buffer after upload. The render never advances the game's RNG.
internal sealed class RusthavenPreview
{
    const int W=896,H=448;
    static Texture2D texture;
    internal static Texture2D Texture=>texture?texture:(texture=new RusthavenPreview().Render());
    readonly Color32[] pixels=new Color32[W*H];
    readonly System.Random random=new System.Random(1146);
    int Next(int limit)=>random.Next(limit);
    static byte Channel(int c)=> (byte)Clamp(c,0,255);
    static Color32 Tint(int rgb,int v=0)=>new Color32(Channel((rgb>>16)+v),
        Channel((rgb>>8&255)+v),Channel((rgb&255)+v),255);

    // The source is measured from the top left. Unity numbers rows from the bottom.
    static int Index(int x,int y)=>(H-y-1)*W+x;

    void Panel(int x,int y,int w,int h,int rgb,int shade=0)
    {
        Color32 c=Tint(rgb,shade);
        int right=Min(W,x+w),bottom=Min(H,y+h);
        for(int j=Max(y,0);j<bottom;j++)
        for(int i=Max(x,0);i<right;i++)pixels[Index(i,j)]=c;
    }

    void Glow(int x,int y,int radius,bool blue)
    {
        for(int j=Max(0,y-radius);j<Min(H,y+radius);j++)
        for(int i=Max(0,x-radius);i<Min(W,x+radius);i++)
        {
            float t=1-((x-i)*(x-i)+(y-j)*(y-j))/(float)(radius*radius);
            if(t<=0)continue;
            int k=Index(i,j);
            Color32 c=pixels[k];
            t*=t*t;
            pixels[k]=new Color32(Channel(c.r+(int)(t*(blue?7:110))),
                Channel(c.g+(int)(t*(blue?78:55))),Channel(c.b+(int)(t*(blue?100:10))),255);
        }
        Panel(x-5,y-1,10,3,blue?0xc0ffff:0xffe6a1);
    }

    void Tank(int x,int y,int r)
    {
        for(int i=-r;i<=r;i++)
        {
            int k=(int)(.66f*Sqrt(r*r-i*i));
            Panel(x+i,y-k,1,k*2+10,0x443832,i<0?15:-10);
            Panel(x+i,y-k,1,k*2+3,0x292326);
            Panel(x+i,y-k,1,k*2,0xa59376);
            Panel(x+i,y-k+2,1,k*2-4,0x675e56,k-2*i);
        }
        Panel(x-2,y-2,5,4,0x433832);
    }

    void Unit(int x,int y,int w,int h,bool roof=false,bool rust=false)
    {
        const int edge=0xb9946d,wall=0x594135;
        int metal=rust?0xab552e:0x716d65;
        Panel(x+10,y+12,w+6,h+12,0x382a26);
        Panel(x+6,y+10,w+5,h+11,0x241d1c);
        Panel(x,y,w,h+15,0x2a2424);
        Panel(x+2,y+h,w-4,13,wall);
        for(int i=4;i<w-3;i+=13)Panel(x+i,y+h,3,13,0x382e2b);
        Panel(x+w/2-9,y+h,18,14,0x201c1e);
        if(roof)
        {
            for(int i=2;i<w-7;i+=7)
            {
                Panel(x+i,y+1,6,h-3,metal,Next(24));
                Panel(x+i,y+1,2,h-3,metal,55);
                Panel(x+i+4,y+h/2,2,h/2-2,metal,-30);
            }
            Panel(x,y+h/2,w,3,0x392c28);
            Panel(x,y+h/2-2,w,2,edge);
        }
        else
        {
            Panel(x+5,y+5,w-10,h-10,wall);
            Panel(x+5,y+5,w-10,9,0x332624);
            Panel(x+5,y+5,9,h-10,0x302728);
            for(int i=0;i<3;i++)
            {
                int a=x+8+Next(w-31),b=y+10+Next(h-27);
                Panel(a+3,b+3,17,11,0x271f20);
                Panel(a,b,15,9,i==0?0x597781:0x9b724f);
                Panel(a+3,b,2,9,0x473b32);
                Panel(a+11,b,2,9,0x473b32);
            }
            if(w>75 && h>54)Tank(x+w/3,y+h/2,16);
            Panel(x,y,w,4,edge);
            Panel(x,y,5,h,edge,-15);
            Panel(x+w-5,y,5,h,edge,-20);
            Panel(x,y+h-5,w,5,edge);
            for(int i=5;i<w-4;i+=14)Panel(x+i,y+h-5,2,5,wall);
            Panel(x+w/2-9,y+h-5,18,5,0x211c1d);
        }
        Glow(x+w/2,y+h,28,roof&&!rust);
    }

    Texture2D Render()
    {
        // Ring road around the workshops. Straight west approach, curved east end.
        for(int y=0;y<H;y++)
        for(int x=0;x<W;x++)
        {
            int dx=Max(0,x-476),dy=y-3;
            float d=Abs(Sqrt(dx*dx+dy*dy)-307);
            int c=d<16?0x343032:d<18?0xce9852:d<21?0x68584b:d<25?0x554435:0x8c6448;
            if(d<1 && (dx==0?x:476+(int)(Atan2(dx,dy)*307))%24<13)c=0xc1996c;
            pixels[Index(x,y)]=Tint(c,d>25?Next(27)-13:0);
        }
        for(int k=0;k<110;k++)
        {
            int x=Next(W),y=Next(H);
            for(int j=0;j<20;j++)
            {
                int a=x+Next(50)-25,b=y+Next(37)-18,s=1+Next(7);
                Panel(a+2,b+2,s+1,s,0x453531);
                Panel(a,b,s,s,0x715340,Next(45));
                Panel(a,b,s,1,0xc08b5b);
            }
        }
        Unit(-6,-24,132,88);Unit(163,4,89,87);Unit(314,7,67,61,true);
        Unit(470,-14,104,97);Unit(622,11,70,88);Unit(818,-5,96,86,true,true);
        Unit(48,109,91,78);Unit(188,129,66,69,true,true);Unit(310,105,95,89);
        Unit(405,139,92,55);Unit(544,116,76,76,true);Unit(638,121,54,46);
        Unit(34,217,96,51,true);Unit(192,225,78,43);Unit(326,221,72,46);
        Unit(477,222,102,45,true,true);Unit(778,226,79,71);
        Unit(27,357,123,78);Unit(182,353,115,98);Unit(297,353,86,67);
        Unit(429,354,68,95,true);Unit(585,333,91,68);Unit(741,359,78,61,true,true);
        // Parked recovery truck and two freestanding fuel tanks.
        Panel(667,276,75,27,0x342622);
        Panel(661,265,76,29,0x292427);
        Panel(664,268,50,21,0x87331e);
        for(int x=667;x<=711;x+=6)Panel(x,269,2,18,0xc3572c);
        Panel(717,267,19,23,0xcb702b);
        Panel(729,270,5,17,0x2d3539);
        Glow(736,274,31,false);
        Tank(847,149,25);Tank(815,177,20);
        // Faint dust over the perimeter, sunlit centre and metal grain.
        for(int y=0;y<H;y++)
        for(int x=0;x<W;x++)
        {
            float u=(x-489)/500f,v=(y-208)/305f;
            int shade=Next(18)-6-(int)(30*(u*u+v*v));
            int idx=Index(x,y);
            var c=pixels[idx];
            pixels[idx]=new Color32(Channel(c.r+shade+10),Channel(c.g+shade+3),Channel(c.b+shade),255);
        }
        var map=new Texture2D(W,H,TextureFormat.RGBA32,true)
            {name="Rusthaven / Chart",wrapMode=TextureWrapMode.Clamp};
        map.SetPixels32(pixels);
        map.Apply(true,true);
        return map;
    }
}
}
