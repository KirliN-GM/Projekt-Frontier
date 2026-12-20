namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// Top-down chart cutaway. Drawn once for both the selector and arrival card.
// This does not load a mission or change the Unity random sequence.
internal sealed class HeliosPreview
{
    const int W=896,H=448;
    const int Void=0x141b29, Iron=0x455468, Trim=0xb9b6aa, Blue=0xb0f2ff, Gold=0xeaa342;
    static Texture2D texture;
    internal static Texture2D Texture=>texture?texture:(texture=new HeliosPreview().Render());
    readonly Color32[] pixels=new Color32[W*H];
    readonly System.Random rng=new System.Random(1209);
    static int Index(int x,int y)=>(H-1-y)*W+x;
    static byte Byte(int v)=>(byte)Clamp(v,0,255);

    void Rect(int x,int y,int w,int h,int rgb,int v=0)
    {
        var c=new Color32(Byte((rgb>>16)+v),Byte(((rgb>>8)&255)+v),Byte((rgb&255)+v),255);
        int right=Min(W,x+w),bottom=Min(H,y+h);
        for(int j=Max(y,0);j<bottom;j++)
        for(int i=Max(x,0);i<right;i++)pixels[Index(i,j)]=c;
    }

    void Pool(int x,int y,int r,int red,int green,int blue)
    {
        for(int j=Max(y-r,0);j<Min(H,y+r);j++)
        for(int i=Max(x-r,0);i<Min(W,x+r);i++)
        {
            float t=1-((x-i)*(x-i)+(y-j)*(y-j))/(float)(r*r);
            if(t<=0)continue;
            int k=Index(i,j);
            var c=pixels[k];
            t*=t;
            pixels[k]=new Color32(Byte(c.r+(int)(red*t)),Byte(c.g+(int)(green*t)),Byte(c.b+(int)(blue*t)),255);
        }
    }

    void Panel(int x,int y,int w,int h,int rgb)
    {
        Rect(x+3,y+5,w+2,h+2,Void);
        Rect(x-1,y-1,w+2,h+3,Void);
        Rect(x,y,w,h,rgb);
        Rect(x,y,w,2,rgb,47);
        Rect(x,y,2,h,rgb,22);
        Rect(x,y+h-3,w,3,rgb,-46);
        Rect(x+w-2,y,2,h,rgb,-25);
    }

    void Cabin(int x,int y,bool bright)
    {
        Panel(x,y,306,160,Trim);
        Rect(x+7,y+6,292,147,Void);
        int floor=bright?0xa2abb9:0x424e61;
        for(int j=0;j<5;j++)
        for(int i=0;i<10;i++)
        {
            int a=x+8+i*29,b=y+8+j*29;
            int shade=rng.Next(14)-9-(i==0?12:0)-(j==0?25:0);
            Rect(a,b,29,29,floor,shade-17);
            Rect(a,b,28,28,floor,shade);
            Rect(a+2,b+2,2,2,floor,shade-22);
        }
        Rect(x+8,y+8,290,8,Iron,-18);
        for(int j=0;j<2;j++)
        {
            int b=y+j*151;
            for(int i=0;i<10;i++)Rect(x+i*30+3,b,2,8,Iron);
            for(int i=0;i<2;i++)
            {
                int a=x+62+i*152;
                Rect(a-8,b,45,9,Void);Rect(a,b+2,29,4,Blue);
                Pool(a+15,b,47,19,66,95);
            }
        }
        int door=y<200?y+145:y-4;
        Panel(x+126,door,54,18,Iron);
        Rect(x+131,door+5,44,5,Blue);
        Rect(x+148,door+4,10,7,0xf3ffff);
        Pool(x+153,door+7,35,16,67,93);
    }

    void Table(int x,int y)
    {
        for(int i=0;i<6;i++)
        {
            float a=i*PI/3;
            Panel(x+(int)(Cos(a)*29)-6,y+(int)(Sin(a)*23)-6,12,11,0x897362);
        }
        for(int i=-20;i<=20;i++)
        {
            int r=(int)(Sqrt(400-i*i)*.8f);
            Rect(x+i,y-r,1,2*r+5,Void);
            Rect(x+i,y-r,1,2*r+1,0xcaaf82);
            Rect(x+i,y-r+2,1,2*r-3,0x816b59,r-i);
        }
        Rect(x-5,y-2,8,4,Trim);
    }

    void Bed(int x,int y)
    {
        Pool(x+10,y+21,56,47,49,56);
        Panel(x,y,24,47,0xd7d8d2);
        Rect(x+2,y,20,5,0xa46c52);
        Rect(x+2,y+7,20,10,0xffffff);
        Rect(x+2,y+19,20,23,0xbec5ce);
        Rect(x+3,y+39,18,3,0x3e93af);
        Rect(x+2,y+44,20,3,0x9c5e41);
    }

    void Console(int x,int y)
    {
        Panel(x,y,44,20,Iron);
        Rect(x+3,y+2,38,12,Void);
        Rect(x+5,y+3,21,9,0x52cab6);
        for(int j=0;j<3;j++)Rect(x+29,y+4+j*3,8,1,Blue);
        Pool(x+15,y+6,23,3,62,47);
    }

    void Grid(int x,int y,int nx,int ny)
    {
        Rect(x,y,nx*32,ny*32,0x1f2738);
        for(int j=0;j<ny;j++)
        for(int i=0;i<nx;i++)
        {
            int a=x+i*32,b=y+j*32;
            Rect(a,b,31,31,Iron,25);
            Rect(a+2,b+2,28,28,Void);
            for(int u=3;u<30;u+=3)Rect(a+u,b+3,1,26,Iron);
            Rect(a+2,b+14,28,2,Iron,-8);
        }
    }

    void Rail(int x)
    {
        Rect(x-3,0,19,H,Void);
        for(int y=-18;y<H;y+=52)
        {
            Panel(x,y,11,48,Trim);
            Rect(x+2,y+4,7,39,Iron);
            Rect(x+4,y+6,4,34,Blue);
            Pool(x+5,y+23,34,7,62,105);
            Panel(x-3,y+40,19,11,Gold);
        }
    }

    Texture2D Render()
    {
        Rect(0,0,W,H,0x364058);
        for(int k=0;k<2000;k++)
        {
            int x=rng.Next(W),y=rng.Next(H),r=rng.Next(4,23);
            if(x>65 && x<830 && y>32 && y<410)continue;
            int value=rng.Next(36)-20;
            for(int j=-r;j<=r;j++)
            {
                int w=r-(Abs(j)+rng.Next(6))/2;
                Rect(x-w,y+j,2*w,1,Iron,value-j-12);
            }
        }
        Panel(54,16,788,410,0x847970);
        Rect(68,25,760,388,Void);
        Grid(33,190,26,2);
        for(int j=0;j<2;j++)
        {
            int y=184+72*j;
            Rect(31,y,832,4,Trim);
            for(int i=0;i<47;i++) Rect(40+i*18,y,9,4,Gold);
            for(int i=0;i<8;i++)
            {
                Rect(67+i*108,y,26,4,Blue);
                Pool(80+i*108,y,46,16,65,112);
            }
        }
        Cabin(78,24,false); Cabin(512,24,false);
        Cabin(78,260,true); Cabin(512,260,true);
        for(int j=0;j<2;j++)
        for(int i=0;i<2;i++)
        {
            int x=108+i*54,y=57+j*51;
            Panel(x,y,46,41,0x687881);
            Rect(x+6,y+5,34,30,Iron);Rect(x+9,y+8,27,24,0x586776);
            Rect(x,y+15,46,5,Gold);
        }
        Panel(229,77,97,46,0x776a5d); Console(238,82); Console(288,53);
        Table(581,72);Table(701,72);Table(563,135);Table(666,135);Table(764,135);
        Pool(665,105,145,35,17,1);
        for(int i=0;i<3;i++){Bed(109+i*76,289); Bed(568+i*77,341);}
        Bed(692,280);Bed(733,293);
        Panel(99,349,240,5,Iron);
        for(int i=0;i<3;i++){Console(117+i*76,380);Console(540+i*48,290);}
        foreach(var x in new[]{337,538})
        {
            Panel(x-13,308,27,27,0x157c6f);
            Rect(x-8,318,17,6,0xf2ffff);Rect(x-3,313,6,16,0xf2ffff);
            Pool(x,321,42,0,35,22);
        }
        // The narrow elevated bridge casts a long shadow on the cross passage.
        for(int i=0;i<19;i++)Rect(500+i,0,1,H,Void,i/2);
        Grid(400,-3,3,15);
        Rail(388);Rail(497);
        for(int j=0;j<4;j++)
        {
            int y=39+j*122;
            for(int i=0;i<9;i++)
            {
                Rect(437+i,y-i,4,4,Gold);
                Rect(454-i,y-i,4,4,Gold);
            }
            Pool(447,y,26,49,21,0);
        }
        for(int y=0;y<H;y++)
        for(int x=0;x<W;x++)
        {
            float u=(x-448)/464f,v=(y-224)/326f;
            int k=Index(x,y),q=rng.Next(14)-5-(int)(38*(u*u+v*v));
            var c=pixels[k];
            pixels[k]=new Color32(Byte(c.r+q),Byte(c.g+q+2),Byte(c.b+q+7),255);
        }
        var result=new Texture2D(W,H,TextureFormat.RGBA32,true)
            {name="Helios / Chart",wrapMode=TextureWrapMode.Clamp};
        result.SetPixels32(pixels);
        result.Apply(true,true);
        return result;
    }
}
}
