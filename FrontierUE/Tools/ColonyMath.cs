// Standalone math support for the authored procedural construction scripts.
// Coordinates and rotations remain Unity-local metres until the last serialization step.
using System;
using Q = System.Numerics.Quaternion;
using V = System.Numerics.Vector3;

namespace UnityEngine
{
    public static class Mathf
    {
        public const float PI=MathF.PI, Deg2Rad=PI/180, Rad2Deg=180/PI;
        public static float Sin(float v)=>MathF.Sin(v);
        public static float Cos(float v)=>MathF.Cos(v);
        public static float Tan(float v)=>MathF.Tan(v);
        public static float Atan(float v)=>MathF.Atan(v);
        public static float Atan2(float y,float x)=>MathF.Atan2(y,x);
        public static float Sqrt(float v)=>MathF.Sqrt(v);
        public static float Pow(float a,float b)=>MathF.Pow(a,b);
        public static int Sign(float v)=>v<0?-1:1;
        public static float Abs(float v)=>MathF.Abs(v);
        public static int Abs(int v)=>Math.Abs(v);
        public static float Min(float a,float b)=>MathF.Min(a,b);
        public static int Min(int a,int b)=>Math.Min(a,b);
        public static float Max(float a,float b)=>MathF.Max(a,b);
        public static float Max(float a,float b,float c)=>MathF.Max(a,MathF.Max(b,c));
        public static float Repeat(float a,float n)=>a-Floor(a/n)*n;
        public static float MoveTowards(float a,float b,float step)=>a+Clamp(b-a,-step,step);
        public static int Max(int a,int b)=>Math.Max(a,b);
        public static int FloorToInt(float v)=>(int)MathF.Floor(v);
        public static int RoundToInt(float v)=>(int)MathF.Round(v);
        public static int CeilToInt(float v)=>(int)MathF.Ceiling(v);
        public static float Floor(float v)=>MathF.Floor(v);
        public static float Clamp(float v,float a,float b)=>Math.Clamp(v,a,b);
        public static int Clamp(int v,int a,int b)=>Math.Clamp(v,a,b);
        public static float Clamp01(float v)=>Math.Clamp(v,0,1);
        public static float Lerp(float a,float b,float t)=>a+(b-a)*Clamp01(t);
        public static float InverseLerp(float a,float b,float v)=>a==b?0:Clamp01((v-a)/(b-a));
        public static float SmoothStep(float a,float b,float t) {t=Clamp01(t);return a+(b-a)*t*t*(3-2*t);}
        // Stable gradient field for the outlying sandstone shapes and tufts only.
        // Authored paths, elevations, posts and collision never depend on this noise.
        public static float PerlinNoise(float x,float y)
        {
            float G(int i,int j)
            {
                uint h=unchecked((uint)(i*1274126177+j*374761393));
                h=(h^(h>>13))*2246822519u;
                float u=(h&1)==0?x-i:y-j,v=(h&1)==0?y-j:x-i;
                return ((h&2)==0?u:-u)+((h&4)==0?v:-v)*.5f;
            }
            int a=FloorToInt(x),b=FloorToInt(y);
            float Fade(float t)=>t*t*t*(t*(t*6-15)+10);
            float f=Fade(x-a);
            return Clamp01(.5f+.63f*Lerp(Lerp(G(a,b),G(a+1,b),f),Lerp(G(a,b+1),G(a+1,b+1),f),Fade(y-b)));
        }
    }

    public struct Vector2
    {
        public float x,y;
        public Vector2(float x,float y){this.x=x;this.y=y;}
        public static Vector2 zero=>default;
        public float sqrMagnitude=>x*x+y*y;
        public float magnitude=>MathF.Sqrt(sqrMagnitude);
        public Vector2 normalized=>magnitude>1e-6f?this*(1/magnitude):default;
        public static Vector2 operator*(Vector2 v,float f)=>new(v.x*f,v.y*f);
        public static Vector2 operator*(float f,Vector2 v)=>v*f;
        public static Vector2 operator+(Vector2 a,Vector2 b)=>new(a.x+b.x,a.y+b.y);
        public static Vector2 operator-(Vector2 a,Vector2 b)=>new(a.x-b.x,a.y-b.y);
    }

    public struct Vector3
    {
        public float x,y,z;
        public Vector3(float x,float y,float z){this.x=x;this.y=y;this.z=z;}
        public V N=>new(x,y,z);
        public static Vector3 From(V v)=>new(v.X,v.Y,v.Z);
        public static Vector3 zero=>default;
        public static Vector3 up=>new(0,1,0);
        public static Vector3 down=>new(0,-1,0);
        public static Vector3 forward=>new(0,0,1);
        public static Vector3 right=>new(1,0,0);
        public static Vector3 back=>new(0,0,-1);
        public static Vector3 one=>new(1,1,1);
        public float sqrMagnitude=>x*x+y*y+z*z;
        public float magnitude=>MathF.Sqrt(sqrMagnitude);
        public Vector3 normalized=>magnitude>1e-6f?this/magnitude:default;
        public void Normalize()=>this=normalized;
        public static Vector3 operator*(Vector3 v,float f)=>new(v.x*f,v.y*f,v.z*f);
        public static Vector3 operator*(float f,Vector3 v)=>v*f;
        public static Vector3 operator/(Vector3 v,float f)=>v*(1/f);
        public static Vector3 operator-(Vector3 a)=>a*(-1);
        public static Vector3 operator+(Vector3 a,Vector3 b)=>new(a.x+b.x,a.y+b.y,a.z+b.z);
        public static Vector3 operator-(Vector3 a,Vector3 b)=>new(a.x-b.x,a.y-b.y,a.z-b.z);
        public static bool operator==(Vector3 a,Vector3 b)=>(a-b).sqrMagnitude<1e-10;
        public static bool operator!=(Vector3 a,Vector3 b)=>!(a==b);
        public override bool Equals(object b)=>b is Vector3 v&&N.Equals(v.N);
        public override int GetHashCode()=>N.GetHashCode();
        public override string ToString()=>$"({x:0.00},{y:0.00},{z:0.00})";
        public static Vector3 Lerp(Vector3 a,Vector3 b,float t)=>LerpUnclamped(a,b,Mathf.Clamp01(t));
        public static Vector3 LerpUnclamped(Vector3 a,Vector3 b,float t)=>a+(b-a)*t;
        public static float Distance(Vector3 a,Vector3 b)=>(a-b).magnitude;
        public static Vector3 Cross(Vector3 a,Vector3 b)=>From(V.Cross(a.N,b.N));
        public static float Dot(Vector3 a,Vector3 b)=>V.Dot(a.N,b.N);
        public static Vector3 MoveTowards(Vector3 a,Vector3 b,float t)=>Distance(a,b)<t?b:a+(b-a).normalized*t;
    }
    public struct Vector4(float x,float y,float z,float w)
    {
        public float x=x,y=y,z=z,w=w;
        public static Vector4 zero=>default;
        public static implicit operator Vector4(Vector3 v)=>new(v.x,v.y,v.z,0);
    }
    public struct Quaternion(Q value)
    {
        public Q q=value;
        public float x=>q.X;
        public float y=>q.Y;
        public float z=>q.Z;
        public float w=>q.W;
        public static Quaternion identity=>new(Q.Identity);
        public static Quaternion Euler(float x,float y,float z)=>new(Q.CreateFromYawPitchRoll(y*Mathf.Deg2Rad,x*Mathf.Deg2Rad,z*Mathf.Deg2Rad));
        public static Quaternion AngleAxis(float angle,Vector3 axis)=>new(Q.CreateFromAxisAngle(axis.normalized.N,angle*Mathf.Deg2Rad));
        public static Quaternion FromToRotation(Vector3 a,Vector3 b)
        {
            a=a.normalized; b=b.normalized;
            float dot=Vector3.Dot(a,b);
            if(dot<-.99999f)return AngleAxis(180,Vector3.Cross(a,MathF.Abs(a.y)>.9f?Vector3.right:Vector3.up));
            return new(Q.Normalize(new Q(Vector3.Cross(a,b).N,1+dot)));
        }
        public static Quaternion LookRotation(Vector3 v)=>Euler(-MathF.Asin(v.normalized.y)*Mathf.Rad2Deg,Mathf.Atan2(v.x,v.z)*Mathf.Rad2Deg,0);
        public static Quaternion Inverse(Quaternion v)=>new(Q.Inverse(v.q));
        public static Quaternion LookRotation(Vector3 f,Vector3 up)
        {
            f=f.normalized;
            Vector3 x=Vector3.Cross(up,f).normalized,y=Vector3.Cross(f,x);
            return new(Q.CreateFromRotationMatrix(new System.Numerics.Matrix4x4(
                x.x,x.y,x.z,0,y.x,y.y,y.z,0,f.x,f.y,f.z,0,0,0,0,1)));
        }
        public static Quaternion operator*(Quaternion a,Quaternion b)=>new(a.q*b.q);
        public static Vector3 operator*(Quaternion a,Vector3 b)=>Vector3.From(V.Transform(b.N,a.q));
    }
    public struct Color(float r,float g,float b,float a=1)
    {
        public float r=r,g=g,b=b,a=a;
        public static Color operator*(Color a,float f)=>new(a.r*f,a.g*f,a.b*f,a.a*f);
        public static Color Lerp(Color u,Color v,float t)=>new(Mathf.Lerp(u.r,v.r,t),Mathf.Lerp(u.g,v.g,t),Mathf.Lerp(u.b,v.b,t),Mathf.Lerp(u.a,v.a,t));
        public static implicit operator Color(Color32 c)=>new(c.r/255f,c.g/255f,c.b/255f,c.a/255f);
        public static implicit operator Color32(Color c)
        {
            byte C(float f)=>(byte)MathF.Round(Mathf.Clamp01(f)*255);
            return new(C(c.r),C(c.g),C(c.b),C(c.a));
        }
    }
    public struct Color32(byte r,byte g,byte b,byte a)
    {
        public byte r=r,g=g,b=b,a=a;
        public static Color32 Lerp(Color32 u,Color32 v,float t)
        {
            byte C(byte a,byte b)=>(byte)Mathf.Lerp(a,b,t);
            return new(C(u.r,v.r),C(u.g,v.g),C(u.b,v.b),C(u.a,v.a));
        }
    }
}
