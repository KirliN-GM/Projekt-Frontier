namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// Ferrum is shown both as a 2:1 full-screen chart and a short strip in the
// destination list. Keep the two aprons and the transfer span in that strip.
internal sealed class FerrumPreview
{
    const int W=896, H=448;
    const int Pit=0x0c1720, Steel=0x3c5965, Lip=0x9caeac, Ochre=0xe79b24, Ice=0xceffff;
    static Texture2D texture;
    internal static Texture2D Texture=>texture?texture:(texture=new FerrumPreview().Render());
    readonly Color32[] pixels=new Color32[W*H];
    readonly System.Random random=new System.Random(1351);
    int Roll(int n)=>random.Next(n);
    static int Index(int x,int y)=>(H-1-y)*W+x;
    static byte Byte(int v)=>(byte)Clamp(v,0,255);

    void Rect(int x,int y,int w,int h,int rgb,int v=0)
    {
        var c=new Color32(Byte((rgb>>16)+v),Byte(((rgb>>8)&255)+v),Byte((rgb&255)+v),255);
        int right=Min(W,x+w),bottom=Min(H,y+h);
        for(int j=Max(y,0);j<bottom;j++)
        for(int i=Max(x,0);i<right;i++)pixels[Index(i,j)]=c;
    }

    void Glow(int x,int y,int r,int red,int green,int blue)
    {
        for(int j=Max(0,y-r);j<Min(H,y+r);j++)
        for(int i=Max(0,x-r);i<Min(W,x+r);i++)
        {
            float t=1-((x-i)*(x-i)+(y-j)*(y-j))/(float)(r*r);
            if(t<=0)continue;
            int k=Index(i,j);
            var c=pixels[k];
            t*=t;
            pixels[k]=new Color32(Byte(c.r+(int)(red*t)),Byte(c.g+(int)(green*t)),Byte(c.b+(int)(blue*t)),255);
        }
    }

    void Lamp(int x,int y)
    {
        Rect(x-19,y-4,38,10,Pit);
        Rect(x-14,y-2,28,4,Ice);
        Glow(x,y,38,4,94,122);
    }

    void Plate(int x,int y,int w,int h,int cut,int rgb)
    {
        for(int j=0;j<h;j++)
        {
            int edge=Min(j,h-1-j),inset=Max(0,cut-edge);
            int a=x+inset,n=w-2*inset;
            Rect(a,y+j,n,1,rgb,edge<2?(j<2?54:-37):0);
            Rect(a,y+j,2,1,rgb,32);
            Rect(a+n-2,y+j,2,1,rgb,-40);
        }
    }

    void Deck(int x,int y,int w,int h,int cut,int paint)
    {
        Plate(x-8,y-7,w+24,h+29,cut+7,Pit);
        Plate(x-6,y-6,w+12,h+12,cut+4,0x69716d);
        Plate(x-3,y-3,w+6,h+6,cut+2,Pit);
        Plate(x,y,w,h,cut,paint);
        for(int j=2;j<h-4;j+=36)
        for(int i=2;i<w-4;i+=44)
        {
            int a=x+i,b=y+j,m=Min(44,w-i-2),n=Min(36,h-j-2);
            if(Min(i,w-i-m)+Min(j,h-j-n)<cut)continue;
            int shade=Roll(25)-13;
            Rect(a,b,m,n,paint,shade-42);
            Rect(a,b,m-1,n-1,paint,shade);
            Rect(a,b,m-1,1,paint,shade+21);
            Rect(a+3,b+3,2,2,paint,-57);
            Rect(a+m-5,b+n-5,2,2,paint,-57);
            for(int k=0;k<8;k++)Rect(a+Roll(m),b+Roll(n),1+Roll(7),1,paint,shade-Roll(32));
        }
    }

    void Pipe(int x,int y,int length,int rgb)
    {
        Rect(x,y-2,length,20,Pit);
        Rect(x,y,length,12,rgb);
        Rect(x,y+1,length,3,rgb,49);
        Rect(x,y+8,length,4,rgb,-40);
        for(int i=4;i<length-9;i+=48)
        {
            Rect(x+i,y-2,10,16,Pit);
            Plate(x+i+1,y-2,6,15,1,Lip);
        }
    }

    void Grill(int x,int y,int w,int h)
    {
        Plate(x,y,w,h,5,0x748185);
        Rect(x+4,y+4,w-8,h-8,Pit);
        for(int i=6;i<w-7;i+=5)Rect(x+i,y+4,2,h-8,Steel);
        Rect(x+4,y+h/2,w-8,2,0x283c42);
    }

    void Caution(int x,int y,int count)
    {
        Rect(x-3,y-2,count*14+7,15,Pit);
        for(int i=0;i<count;i++)
        for(int j=0;j<10;j++)Rect(x+i*14+6-j/2,y+j,7,1,0xffbd3f);
    }

    void Disc(int x,int y,int r,int rgb)
    {
        for(int j=-r;j<=r;j++)
        {
            int half=(int)Sqrt(r*r-j*j);
            Rect(x-half,y+j,2*half+1,1,rgb,-j);
        }
    }

    void Vessel(int x,int y,int r,bool hot)
    {
        Disc(x+4,y+7,r+5,Pit);
        Disc(x,y,r+3,Pit);
        Disc(x,y,r,Lip);
        Disc(x,y,r-3,Steel);
        Disc(x,y,r-8,Pit);
        for(int i=0;i<8;i++)
        {
            float a=i*PI/4;
            int u=x+(int)(Cos(a)*(r-5)),v=y+(int)(Sin(a)*(r-5));
            Rect(u-2,v-2,4,4,0xc0caca);
        }
        if(hot)
        {
            Disc(x,y,r-12,0xff5911);
            Disc(x-2,y+2,r-17,0xffbb27);
            Disc(x-3,y+3,r-22,0xfff6bb);
            for(int j=0;j<r*3;j++)
            {
                int u=Roll(2*r)-r,v=Roll(2*r)-r;
                if(u*u+v*v<(r-14)*(r-14))
                    Rect(x+u,y+v,1+Roll(7),1+Roll(2),0xff9641,Roll(99));
            }
            Glow(x,y,2*r,110,38,0);
        }
        else
        {
            Disc(x,y,r-10,0x62818d);
            Rect(x-7,y-3,14,6,Pit);
            Rect(x-5,y-2,10,3,Ice);
        }
    }

    void Basalt()
    {
        Rect(0,0,W,H,0x22303a);
        for(int i=0;i<2050;i++)
        {
            int x=Roll(W),y=Roll(H),r=5+Roll(23);
            if(x>105 && x<745 && y>110 && y<385)continue;
            int shade=Roll(35)-18,slope=Roll(7)-3;
            for(int j=-r;j<r;j++)
            {
                int m=r-Abs(j)*2/3-Roll(3),a=x+j*slope/5;
                Rect(a-m,y+j,2*m,1,0x38424a,shade-j);
                Rect(a-m,y+j,m/2,1,0x38424a,shade-j+19);
                Rect(a+m/3,y+j,2*m/3,1,0x38424a,shade-j-20);
            }
        }
    }

    void Freight(int x,int y)
    {
        Plate(x+3,y+5,38,33,5,Pit);
        Plate(x,y,38,33,5,0xa6987a);
        Plate(x+4,y+4,30,25,3,0x585043);
        for(int i=6;i<35;i+=21)Rect(x+i,y,5,32,0xc3b89e);
        Rect(x+14,y+11,10,9,Pit);
        Rect(x+15,y+12,8,3,0xeee6c9);
    }

    void Arrow(int x,int y)
    {
        for(int i=0;i<2;i++)
        for(int j=-11;j<=11;j++)
            Rect(x+16*i-Abs(j),y+j,8,1,0xffedb5);
    }

    void Foundry()
    {
        // The narrow feed from the north opens into the eastern loading apron.
        Deck(136,95,609,228,27,0x263e49);
        for(int i=0;i<3;i++)Pipe(174,30+i*18,379,i==1?0xa75529:0x5d7071);
        Grill(198,20,45,68);
        Deck(427,17,384,177,23,0xf2ab27);
        Deck(424,88,265,121,10,Steel);
        Deck(332,80,113,109,8,0x284150);
        Grill(347,91,82,86);
        Lamp(386,85);
        Caution(506,27,9);
        Arrow(663,51);
        Freight(706,29);
        Freight(750,29);
        Grill(732,95,48,75);
        Lamp(755,174);
        Lamp(654,85);
        for(int j=0;j<2;j++)
        {
            Vessel(544+j*87,151,35,false);
            Rect(537+j*87,89,13,16,Lip);
        }
        // West boiler gallery and the hot metal channel.
        Deck(73,79,242,104,11,0x486573);
        for(int j=0;j<3;j++)
        {
            Pipe(5,99+j*20,112,0xa75229);
            Vessel(132+j*70,130,31,j==2);
        }
        Lamp(194,76);
        Deck(49,214,309,194,27,Ochre);
        Deck(125,268,158,91,8,0x304753);
        Grill(142,281,64,62);
        Vessel(238,311,27,true);
        Lamp(198,358);
        Caution(149,226,11);
        Arrow(107,244);
        Freight(297,349);
        Arrow(252,392);
        Caution(105,386,8);
        Grill(59,274,35,74);
        // Power trunk between the two wings and a blue-lit casting hall.
        Grill(384,261,116,132);
        for(int i=0;i<3;i++)Pipe(466,298+i*22,408,i==1?0xc47830:0x6a8188);
        Deck(558,237,251,120,14,0x547684);
        Grill(705,276,83,56);
        for(int i=0;i<2;i++)
        {
            Vessel(602+i*66,298,28,false);
            Lamp(592+i*185,237);
            Lamp(634+i*68,356);
        }
        Caution(739,248,3);
        Glow(681,297,100,0,45,55);
        for(int i=0;i<3;i++)
        {
            int x=707+i*33;
            Rect(x-3,356,26,38,Pit);
            Rect(x,356,16,38,Steel);
            Rect(x+3,356,5,38,Lip);
        }
        Deck(692,381,113,48,5,Steel);
        Grill(701,392,95,25);
        Lamp(749,382);
    }

    void Transfer()
    {
        // Diagonal transfer bridge. The rail shadows cross the pipe gallery.
        for(int j=0;j<203;j++)
        {
            int y=99+j,x=547-j;
            Rect(x-61,y+14,153,1,Pit);
            Rect(x-66,y,132,1,Lip);
            Rect(x-60,y,120,1,Pit);
            Rect(x-51,y,102,1,0x5a6660);
            Rect(x-45,y,90,1,0xc17a1d);
            Rect(x-31,y,62,1,0x384551);
            Rect(x-26,y,52,1,Pit);
            for(int i=-24;i<25;i++)
            {
                int n=(j*2-i+64)%18;
                if(n<7)Rect(x+i,y,1,1,Steel,16-n*5);
            }
            if(j%47<18)
            {
                Rect(x-58,y,4,1,Ice);
                Rect(x+54,y,4,1,Ice);
            }
        }
        for(int j=0;j<4;j++)
        {
            Glow(484-j*47,106+j*47,27,0,60,78);
            Glow(596-j*47,106+j*47,27,0,60,78);
        }
        Plate(280,291,127,33,8,Pit);
        Caution(297,301,6);
        Plate(484,80,127,33,8,Pit);
        Caution(501,90,6);
        Vessel(448,199,48,true);
        for(int i=0;i<72;i++)
        {
            int x=399+Roll(113),y=142+Roll(105);
            Rect(x,y,1+Roll(3),1+Roll(2),0xffcf6e);
        }
        Glow(448,199,122,57,20,0);
        Glow(446,197,47,45,22,6);
    }

    Texture2D Render()
    {
        Basalt();
        Foundry();
        Transfer();
        Glow(747,73,112,59,39,9);
        Glow(138,263,141,56,19,0);
        for(int y=0;y<H;y++)
        for(int x=0;x<W;x++)
        {
            float u=(x-448)/470f,v=(y-224)/310f;
            int k=Index(x,y),q=Roll(17)-6-(int)(30*(u*u+v*v));
            var c=pixels[k];
            pixels[k]=new Color32(Byte(c.r+q),Byte(c.g+q+1),Byte(c.b+q+4),255);
        }
        var result=new Texture2D(W,H,TextureFormat.RGBA32,true)
            {name="Ferrum / Chart",wrapMode=TextureWrapMode.Clamp};
        result.SetPixels32(pixels);
        result.Apply(true,true);
        return result;
    }
}
}
