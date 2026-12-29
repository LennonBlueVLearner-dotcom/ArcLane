#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "ArcEdgeComponent.h"

// Sample-only low poly geometry. Colors in the palette are sRGB, the mesh stores linear bytes.
namespace Court
{
using V = FVector;
using C = FLinearColor;
constexpr double Tau = 6.283185307179586;
inline V Up(double H) {return V(0,0,H);}
inline V Polar(double T,double R=1.) {return V(FMath::Cos(T)*R,FMath::Sin(T)*R,0);}
inline C Ink(uint32 Hex)
{
    return C::FromSRGBColor(FColor((Hex>>16)&255,(Hex>>8)&255,Hex&255));
}
inline C Mix(const C& A,const C& B,double T) {return A+(B-A)*float(T);}
inline double Ease(double T) {T=FMath::Clamp(T,0.,1.); return T*T*(3.-2.*T);}
inline C Lit(C Paint,V N)
{
    const double L = N | V(.785,.26,.56);
    return Paint * float(.75+.26*N.Z+.40*L)+C(.002f,.004f,.011f)*float(1.-L);
}

struct FBrush
{
    TArray<V> Vert;
    TArray<FColor> Colors;
    TArray<int32> Ind;
    void Submit(UProceduralMeshComponent* Mesh, int32 Section=0)
    {
        Mesh->CreateMeshSection(Section,Vert,Ind,{}, {},Colors,{},false);
    }
    void Pt(V P,C Color)
    {
        Vert.Add(P);
        Colors.Add(Color.ToFColor(false));
    }
    void Tri(V A,V B,V D,C Ca,C Cb,C Cd)
    {
        const int32 I=Vert.Num();
        Pt(A,Ca); Pt(B,Cb); Pt(D,Cd);
        Ind.Add(I); Ind.Add(I+1); Ind.Add(I+2);
    }
    void Tri(V A,V B,V D,C Paint){Tri(A,B,D,Paint,Paint,Paint);}
    void Quad(V A,V B,V D,V E,C Ca,C Cb,C Cd,C Ce)
    {
        const int32 I=Vert.Num();
        Pt(A,Ca); Pt(B,Cb); Pt(D,Cd); Pt(E,Ce);
        Ind.Add(I); Ind.Add(I+1); Ind.Add(I+2); Ind.Add(I); Ind.Add(I+2); Ind.Add(I+3);
    }
    void Quad(V A,V B,V D,V E,C P){Quad(A,B,D,E,P,P,P,P);}
    void Block(V P,V X,V Y,V Z,C Paint)
    {
        auto Pair = [&](V A,V B,V N){
            const V D=N.GetSafeNormal();
            Quad(P+N-A-B,P+N+A-B,P+N+A+B,P+N-A+B,Lit(Paint,D));
            Quad(P-N-A-B,P-N+A-B,P-N+A+B,P-N-A+B,Lit(Paint,-D));
        };
        Pair(X,Y,Z); Pair(Y,Z,X); Pair(Z,X,Y);
    }
    void Box(V P,V Half,C Paint)
    {
        Block(P,V(Half.X,0,0),V(0,Half.Y,0),Up(Half.Z),Paint);
    }
    void Rod(V A,V B,double R,double End,C Paint,int Sides=8,double Aspect=1.)
    {
        const V D=(B-A).GetSafeNormal();
        V X,Y;
        D.FindBestAxisVectors(X,Y);
        auto Rim=[&](double T){return X*FMath::Cos(T)+Y*(FMath::Sin(T)*Aspect);};
        V L = X;
        for (int I=1;I<=Sides;++I)
        {
            const V H=Rim(I*Tau/Sides);
            const C Shade=Lit(Paint,((L+H)*.5 + D*((R-End)/FMath::Max((B-A).Size(),.1))).GetSafeNormal());
            Quad(A+L*R,A+H*R,B+H*End,B+L*End,Shade);
            if(End>.01) Tri(B,B+H*End,B+L*End,Lit(Paint,D));
            if(R>.01) Tri(A,A+H*R,A+L*R,Lit(Paint,-D));
            L=H;
        }
    }
    void Ring(V P,double R,double Width,C Paint,int Count=72,double Arc=Tau,double Start=0)
    {
        V L=Polar(Start);
        for(int I=1;I<=Count;++I)
        {
            const V H=Polar(Start+Arc*I/Count);
            Quad(P+L*(R-Width),P+H*(R-Width),P+H*R,P+L*R,Paint);
            L=H;
        }
    }
    void Ellipse(V P,V X,V Y,C Paint,int Sides=18)
    {
        V L=X;
        for(int I=1;I<=Sides;++I)
        {
            const V H=X*FMath::Cos(Tau*I/Sides)+Y*FMath::Sin(Tau*I/Sides);
            Tri(P,P+L,P+H,Paint);
            L=H;
        }
    }
    void Gem(V P, V Half,C Paint,int Sides=7)
    {
        V Low=P-Up(Half.Z), High=P+Up(Half.Z);
        V L(Half.X,0,0);
        const C Top=Mix(Paint,Ink(0xffdc93),.19);
        for(int I=1;I<=Sides;++I)
        {
            V H=Polar(Tau*I/Sides)*Half;
            const C Face=Lit(Paint,(H+L).GetSafeNormal());
            Tri(High,P+L,P+H,Top,Face,Face);
            Tri(Low,P+L,P+H,Paint*.4f,Face,Face);
            L=H;
        }
    }
};

struct FPiece { V Center, Half; };
struct FFigure
{
    V Foot = V::ZeroVector;
    double Yaw = 0;
    double Stride = 0;
    double Move = 0;
    double Flinch = 0;
    double Swing = -1;
    bool bEnemy = false;
    bool bShield = false;
    int32 Index = 0;
};
struct FBurst
{
    V Point;
    double Age;
    bool bBlock;
};

void Landscape(FBrush& Mesh,TArray<FPiece>& Walls);
void SlidingGate(FBrush& Mesh);
FArcBladePose Blade(const FFigure& F);
void Fighter(FBrush& Mesh,const FFigure& F,double Time);
void Particles(FBrush& Mesh,double Time,const TArray<FBurst>& Sparks);
}
