namespace Frontier.Campaign
{
using UnityEngine;
using System.Collections.Generic;

public sealed partial class ColonyWorks
{
    readonly List<MeshRenderer> deck=new();

    MeshRenderer defence;
    public void DefenceRing(Vector3 center,bool on)
    {
        if(!on){if(defence)defence.enabled=false;return;}
        if(!defence){
            const int count=96;
            for(int i=0;i<count;i++){
                float angle=i*(2*Mathf.PI/count);
                var radius=P(Mathf.Sin(angle),0,Mathf.Cos(angle));
                var tangent=P(Mathf.Cos(angle),0,-Mathf.Sin(angle));
                Color32 light=new(66,249,215,34);
                Quad(radius*8+Vector3.up*.067f,radius*.098f,tangent*.236f,light);
                if(i%4==0) Quad(radius*7.7f+Vector3.up*.066f,radius*.17f,tangent*.035f,light);
            }
            defence=Finish("Protection perimeter");
        }
        defence.transform.position=center;
        defence.enabled=true;
    }

    void BuildSeal(float z)
    {
        seal=Solid(P(0,3,z),P(46,6,.86f),"Security lock");
        Box(P(0,3,z),45,6,.72f,Dark);
        Color32 warn=new(255,123,41,38);
        for(int k=-6;k<=6;k++)
        {
            float x=k*3.35f;
            Box(P(x,2.95f,z),3.29f,5.84f,.755f,Steel);
            Box(P(x,2.85f,z),3.05f,4.4f,.78f,plate);
            Box(P(x,3.3f,z),2.74f,2.45f,.80f,Dark);
            for(int j=0;j<3;j++)
                Box(P(x,2.7f+j*.52f,z),2.46f,.28f,.83f,Steel);
            for(int j=-1;j<=1;j+=2){
                Box(P(x+1.53f*j,3,z),.14f,5.56f,.825f,Dark);
                Box(P(x+.33f*j,1.35f,z),.9f,.12f,.834f,warn,38*-j);
            }
            Box(P(x,5.12f,z),3.18f,.12f,.85f,warn);
            Box(P(x,.2f,z),3.16f,.12f,.85f,accent);
        }
        bulkhead=Finish("Quarantine door").transform;
    }

    void ConstructDeck(int map)
    {
        plate=map switch {
            6=>new(51,131,185,255),7=>new(164,55,26,255),8=>new(174,123,59,255),
            9=>new(66,56,131,255),_=>new(169,130,54,255)};
        Color32 floor=map switch {
            6=>new(184,210,226,255),7=>new(103,85,79,255),8=>new(114,123,134,255),
            9=>new(80,77,115,255),_=>new(71,73,91,255)};
        material.SetColor("_Mist",map switch {
            6=>new Color(.31f,.6f,.76f),7=>new Color(.50f,.145f,.061f),
            8=>new Color(.06f,.11f,.144f),9=>new Color(.06f,.061f,.186f),
            _=>new Color(.12f,.091f,.059f)});
        // Four independent edge samples per strip keep the plate flush with curved walls.
        void Strip(float a,float b,float u,float v,float y, Color32 color)
        {
            Vector3 At(float z,float t)=>P(ColonyPath.Center(z)+t*ColonyPath.Width(z),y,z);
            int k=pos.Count;
            pos.Add(At(a,u));pos.Add(At(b,u));pos.Add(At(b,v));pos.Add(At(a,v));
            for(int i=0;i<4;i++){colors.Add(color);normals.Add(Vector3.up);}
            indices.Add(k);indices.Add(k+1);indices.Add(k+2);
            indices.Add(k);indices.Add(k+2);indices.Add(k+3);
        }
        for(int sec=0;sec<ColonyPath.Count;sec++){
            int low=sec==0?-20:sec*50, high=sec==ColonyPath.Count-1?ColonyPath.End:sec*50+50;
            var trim=Color32.Lerp(floor,Dark,.31f);
            for(int z=low;z<high;z+=2){
                // Base, expansion joints, service conduits and running lights.
                Strip(z,z+2,-1.005f,1.005f,-.024f,Dark);
                int cols=map==8?7:map==10?9:5;
                for(int i=0;i<cols;i++){
                    var t=Color32.Lerp(floor,trim,Mathf.Abs((z*17+i*23+sec*3)%11)*.057f);
                    float u=i*2f/cols-1;
                    Strip(z+.016f,z+1.984f,u+.001f,u+2f/cols-.001f,0,t);
                }
                for(int d=-1;d<=1;d+=2){
                    void Line(float p,float thick,float y,Color32 paint)
                        =>Strip(z,z+2,d*p-thick,d*p+thick,y,paint);
                    Line(.94f,.054f,.006f,Dark);
                    Line(.915f,.009f,.009f,plate);
                    Line(.96f,.005f,.011f,z%8==0?accent:Steel);
                    float lane=map switch {6=>.58f,7=>.46f,8=>.69f,9=>.78f,_=>.31f};
                    Line(lane,.032f,.005f,trim);
                    Line(lane-.024f,.005f,.009f,plate);
                    if(z%6!=0 || map==10)Line(lane,.003f,.012f,accent);
                    float x=ColonyPath.Center(z+1)+d*ColonyPath.Width(z+1);
                    Box(P(x,-.25f,z+1),.29f,.49f,2.1f,Steel);
                    if(z%4==0){
                        Box(P(x-d*.48f,.1f,z+1),.62f,.22f,1.68f,plate);
                        Box(P(x-d*.48f,.214f,z+1),.33f,.027f,1.39f,accent);
                    }
                    if(z%10==0 && z>0 && z<ColonyPath.Final){
                        Box(P(x-d*.06f,.5f,z+1),.48f,1.04f,.46f,Dark);
                        Box(P(x-d*.06f,.86f,z+1),.5f,.14f,.48f,accent);
                    }
                    if(map==7 || map==8){
                        for(int j=0;j<4;j++){
                            float at=z+.5f*j+.1f;
                            Box(P(ColonyPath.Center(at)+d*.815f*ColonyPath.Width(at),.009f,at),1.1f,.024f,.18f,Dark);
                        }
                    }
                }
            }
            if(sec<ColonyPath.Count-1){
                for (int j=0;j<2;j++) for(int d=-1;d<=1;d+=2){
                    float z=sec*50+8+j*.94f;
                    Vector3 u=P(.74f,0,-.32f*d);
                    Quad(P(ColonyPath.Center(z)+d*.72f,.025f,z),P(0,0,.097f),u,accent);
                }
            }
            deck.Add(Finish("Transit "+(sec+1)));
        }
    }
}
}
