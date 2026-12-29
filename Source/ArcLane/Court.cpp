#include "CourtMesh.h"

namespace Court
{
namespace
{
const C Wood=Ink(0x9c3429), Beam=Ink(0x502135), Wall=Ink(0xf6cca2), Roof=Ink(0x284254);
const C Brass=Ink(0xeeb568), Black=Ink(0x202239), Stone=Ink(0x68617a), Mint=Ink(0x63bfa9);

void Horizon(FBrush& M,FRandomStream& Rand)
{
    const int32 Sky[] = {0x5a6294,0xe38491,0xffb686,0xffdda9,0xf69f86,0xb8788a,0x465682,0x163b6c};
    const double Z[] = {-31000,-3900,-900,0,2500,5700,10600,30000};
    for (int I=0;I<100;++I)
    {
        const V U=Polar(Tau*I/100,16000), W=Polar(Tau*(I+1)/100,16000);
        for(int K=1;K<8;++K)
        {
            const C A=Ink(Sky[K-1]),B=Ink(Sky[K]);
            M.Quad(U+Up(Z[K-1]),W+Up(Z[K-1]),W+Up(Z[K]),U+Up(Z[K]), A,A,B,B);
        }
    }
    M.Ellipse(Up(28000),V(18000,0,0),V(0,18000,0),Ink(Sky[7]),64);
    M.Ellipse(Up(-28000),V(18000,0,0),V(0,18000,0),Ink(Sky[0]),64);
    const V Sun=V(12600,3340,1420);
    M.Ellipse(Sun,V(-205,770,0),Up(800),Ink(0xfff5c2),76);
    M.Ellipse(Sun-V(6,0,0),V(-193,728,0),Up(752),Ink(0xfffce1),76);
    for (int I=0;I<100;++I)
    {
        const double A = Rand.FRand()*Tau;
        const V P=Polar(A,11500)+Up(Rand.FRandRange(440,4200));
        const V X=Polar(A+Tau/4,Rand.FRandRange(350,1800));
        const C Tint=Mix(Ink(0xffd3a4),Ink(0xfdad91),FMath::Min(1.,P.Z/4200));
        M.Tri(P-X,P+X,P+X*.16+Up(Rand.FRandRange(18,137)),Tint);
    }
    for(int K=0;K<4;++K)
    {
        const double R=9800-1750*K;
        V Last=V::ZeroVector;
        for(int I=0;I<=320;++I)
        {
            const double A=Tau*I/320;
            const double H=(.075-.042*K+.044*FMath::Sin(9*A+K)+.021*FMath::Cos(25*A-7*K)+
                .023*FMath::Sin(16*A+2*K)+Rand.FRandRange(-.012f,.012f))*R;
            const V P=Polar(A,R)+Up(H);
            const C High=Mix(Ink(0xf49784),Ink(0x54547a),K/3.);
            const C Mist=Mix(Ink(0xffcf9d),Ink(0xd09093),K/3.);
            if(I)
            {
                M.Quad(Last,P,V(P.X,P.Y,-1500),V(Last.X,Last.Y,-1500),High,High,Mist,Mist);
                M.Quad(V(Last.X,Last.Y,-1500),V(P.X,P.Y,-1500),P-Up(8500),Last-Up(8500),Mist);
            }
            Last=P;
        }
    }
}

void Eaves(FBrush& M,V Center,double X,double Y,double Height,C Tint, bool Detail)
{
    for(int Side:{-1,1})
    {
        auto Surface=[&](double A,double B)
        {
            const double Z=Height*((1.-A)*(1.-A)+.24*B*B*B*B*A);
            return Center+V(Side*A*X,B*Y*(.83+.17*A),Z);
        };
        for(int I=0;I<12;++I)
        {
            const double L=I/6.-1, R=(I+1)/6.-1;
            for (int J=0;J<4;++J)
            {
                const double S=J*.25;
                M.Quad(Surface(S,L),Surface(S,R),Surface(S+.25,R),Surface(S+.25,L),
                    Tint*float(.60+.12*J+.18*Side));
                if(Detail) M.Rod(Surface(S,L),Surface(S+.25,L),4,4,Tint*1.25f,4);
            }
            M.Rod(Surface(1,L),Surface(1,R),9,9,Beam,5);
            M.Rod(Surface(1,L)+Up(7),Surface(1,R)+Up(7),3,3,Brass,5);
        }
        for(int Sign:{-1,1})
        {
            M.Tri(Center+V(0,Sign*Y*.7,0),Surface(0,Sign),Surface(1,Sign),Wood);
            M.Rod(Surface(1,Sign),Surface(1,Sign)+V(35*Side,36*Sign,46),11,1,Brass,6);
        }
    }
    M.Box(Center+Up(Height),V(13,.9*Y,12),Black);
}

void Spire(FBrush& M,V Base,int Floors,double Scale,C Tint)
{
    M.Rod(Base,Base+Up(Scale*165*Floors+270),14,5,Tint,6);
    for(int I=0;I<Floors;++I)
    {
        const double R=(270.-I*25)*Scale;
        const V P=Base+Up(165.*Scale*I);
        M.Box(P+Up(80.*Scale),V(R*.66,R*.66,90.*Scale),Tint);
        for(int Side:{-1,1}) for(int J=-2; J<=2; ++J)
        {
            const C Window=J%2==0 ? Ink(0xffca72) : Ink(0xff8442);
            M.Box(P+V(Side*R*.668,J*R*.234,80*Scale),V(3,R*.081,35*Scale),Window);
            M.Box(P+V(J*R*.234,Side*R*.668,80*Scale),V(R*.081,3,35*Scale),Window);
        }
        Eaves(M,P+Up(115*Scale),R,R,100.*Scale,Tint,false);
    }
    for(int I=0;I<6;++I)
        M.Gem(Base+Up(Scale*165*Floors+70+32*I),V(40-I*5,40-I*5,20),Brass);
}

void Maple(FBrush& M,FRandomStream& R,V P,double Scale,bool Far)
{
    const C Bark=Far?Ink(0x573454):Ink(0x422535);
    V Mid=P+V(R.FRandRange(-48,48),31,215)*Scale;
    M.Rod(P,Mid,40*Scale,20*Scale,Bark);
    for(int I=0;I<9;++I)
    {
        const V Delta=Polar(2.4*I,R.FRandRange(85,305))*Scale;
        const V B=Mid+Up(R.FRandRange(75,174)*Scale)+Delta*.46;
        const V H=B+Up(R.FRandRange(40,190)*Scale)+Delta*.54;
        M.Rod(Mid,B,18*Scale,11*Scale,Bark,6);
        M.Rod(B,H,12*Scale,4*Scale,Bark,6);
        for(int J=0;J<8;++J)
        {
            const V Center=H+Polar(4.1*J,J*18.*Scale)+Up(R.FRandRange(-37,41)*Scale);
            const C Leaf=Mix(Ink(Far?0x8b3748:0xb3232e),Ink(Far?0xc4574d:0xff8e32),R.FRand());
            M.Gem(Center,V(99,80,62)*Scale,Leaf,6);
            if(!Far)
            {
                for(int K=0;K<9;++K)
                {
                    const V D=Polar(K*2.4,R.FRandRange(70,113)*Scale)+Up(R.FRandRange(-38,38)*Scale);
                    M.Tri(Center+D,Center+D+V(6,16,12),Center+D+V(-12,6,-18),Leaf);
                }
            }
        }
    }
}

void Lantern(FBrush& M,V P)
{
    M.Rod(P+Up(-53),P+Up(5),3,3,Black,5);
    M.Rod(P-Up(26),P-Up(18),28,41,Ink(0xff6327),10);
    M.Rod(P-Up(20),P+Up(22),42,42,Ink(0xffae55),10);
    M.Rod(P+Up(22),P+Up(32),42,21,Ink(0xff7525),10);
    for(int Sign:{-1,1}) M.Rod(P+Up(32*Sign),P+Up(37*Sign),20,20,Brass,8);
    for(int I=0;I<8;++I)
    {
        const V D=Polar(Tau*I/8,41);
        M.Rod(P+D-Up(19),P+D+Up(22),1.3,1.3,Wood,4);
    }
    M.Rod(P-Up(40),P-Up(80),4,8,Wood,6);
}

void Paving(FBrush& M,FRandomStream& R)
{
    M.Box(V(0,0,-40),V(1600,1200,38),Ink(0x373643));
    for(int I=-16;I<16;++I)
    for(int J=-12;J<12;++J)
    {
        const V P(I*100.+50,J*100.+50,0);
        const C Slate=Mix(Ink(0x626175),Ink(0x919097),R.FRand());
        const C Tile=Mix(Slate,Ink(0xc7a194),Ease(P.X/1400.)*.54);
        const V X(49.55,0,0),Y(0,49.55,0);
        M.Quad(P-X-Y,P+X-Y,P+X+Y,P-X+Y,Tile*.89f,Tile,Tile*.97f,Tile*.86f);
        M.Quad(P-X-Y,P+X-Y,P+X-Y*.976,P-X-Y*.976,Tile*1.26f);
        for(int K=0;K<4;++K)
        {
            const V A=P+V(R.FRandRange(-39,39),R.FRandRange(-39,39),.06);
            M.Tri(A,A+V(8,2,0),A+V(3,3,0),Tile*.79f);
        }
    }
    const C Gold=Ink(0xf5c688);
    const V Center(435,0,.55);
    for(double Radius:{252.,267.,459.,473.})
        M.Ring(Center,Radius,4,Gold,144);
    for(int I=0;I<24;++I)
    {
        const V D=Polar(I*Tau/24),N=Polar(I*Tau/24+Tau/4);
        M.Quad(Center+D*281,Center+D*318+N*18,Center+D*432,Center+D*318-N*18,Gold);
        M.Tri(Center+D*193,Center+D*238-N*13,Center+D*238+N*13,Ink(0x403f54));
        M.Ring(Center+Up(.08),451,8,I%2?Gold:Stone,6,Tau/26,I*Tau/24);
    }
    for(int Side:{-1,1})
    {
        for(int Y:{540,549,990}) M.Box(V(0,Side*Y,.18),V(1550,1.6,.12),Brass);
        for(int X:{1450,-1450}) M.Box(V(X,Side*532,.2),V(3,530,.1),Brass);
    }
    for(int I=0;I<2350;++I)
    {
        const V P(R.FRandRange(-1470,1470),R.FRandRange(-1130,1130),R.FRandRange(.83,1.2));
        if (P.Size()<600 && I%5) continue;
        const C Leaf=Mix(Ink(0xab3334),Ink(0xffb14d),R.FRand());
        const double T=R.FRand()*Tau;
        M.Tri(P,P+Polar(T,9)+Up(1),P+Polar(T+1,5),Leaf);
    }
}
}

void Landscape(FBrush& M,TArray<FPiece>& Walls)
{
    FRandomStream R(16517);
    Horizon(M,R);
    Spire(M,V(3290,-1190,-550),7,1.36,Ink(0x59344d));
    Spire(M,V(-2860,2400,-620),6,1.5,Ink(0x6e3b56));
    Spire(M,V(2900,2350,-450),4,1.,Ink(0x673956));
    Paving(M,R);
    auto Pillar=[&](V P,double H,double W)
    {
        M.Box(P+Up(H*.5),V(W,W,H*.5),Wood);
        for(int Side:{-1,1})
        {
            M.Box(P+V(Side*(W+1),0,H*.5),V(1,W*.24,H*.5-20),Ink(0xe05a32));
            M.Box(P+V(0,Side*(W+1),H*.5),V(W*.24,1,H*.5-20),Ink(0xc74631));
        }
        for(double Z:{25.,H-29.})
        {
            M.Box(P+Up(Z),V(W+5,W+5,21),Beam);
            for(double S:{-1.,1.}) M.Box(P+Up(Z+19*S),V(W+6,W+6,3),Brass);
        }
        M.Box(P+Up(10),V(W+11,W+11,10),Stone);
        const V A=P+Up(.7),D=V(-H*.83,-H*.31,0);
        const C Shadow=Ink(0x45435b);
        M.Quad(A+V(0,-W,0),A+V(0,W,0),A+D+V(0,W,0),A+D-V(0,W,0),Shadow,Shadow,Stone,Stone);
        Walls.Add({P+Up(H*.5),V(W+6,W+6,H*.5)});
    };

    // Front posts and the low screen are real camera and weapon cover.
    for (double Y:{-670.,0.,670.})
    {
        const V P(-260,Y,0);
        Pillar(P,508,29);
        Lantern(M,P+V(0,104,367));
    }
    M.Box(V(-260,0,493),V(51,870,24),Beam);
    M.Box(V(-260,0,466),V(48,870,4),Brass);
    Walls.Add({V(-260,0,517),V(135,870,56)});
    Eaves(M,V(-260,0,530),164,937,137,Roof,true);
    for (int Side:{-1,1})
    {
        const V P(1380,Side*355,0);
        Pillar(P,490,36);
        Lantern(M,P+V(-4,-Side*115,380));
        M.Box(P+V(0,Side*112,287),V(11,60,148),Wood);
        M.Box(P+V(-12,Side*112,152),V(2,60,5),Brass);
        M.Ellipse(P+V(-13,Side*112,300),V(0,45,0),Up(45),Brass,6);
        M.Ellipse(P+V(-14,Side*112,300),V(0,29,0),Up(29),Wood,6);
        Maple(M,R,V(1215,Side*890,0),1.42,false);
        Maple(M,R,V(-1190,Side*905,0),1.55,false);
        Walls.Add({V(1215,Side*890,202),V(53,55,202)});
        Walls.Add({V(-1190,Side*905,202),V(50,51,202)});
        for(int I=-3;I<=3;++I)
        {
            V Q(I*445,Side*1120,0);
            Pillar(Q,405,21);
            M.Box(Q+V(0,0,394),V(237,24,25),Beam);
            M.Box(Q+V(0,0,415),V(237,46,12),Roof);
            Lantern(M,Q+V(95,0,297));
            Maple(M,R,Q+V(0,Side*675,-210),1.8,true);
        }
        // A continuous low balustrade and taller side walls.
        for(int I=-15;I<=15;++I)
        {
            const V Q(I*100,Side*1130,0);
            M.Box(Q+Up(50),V(7,7,50),Wood);
            M.Gem(Q+Up(106),V(12,12,16),Brass,5);
        }
        M.Box(V(0,Side*1130,92),V(1560,10,6),Wood);
        M.Box(V(0,Side*1130,34),V(1560,9,6),Beam);
        Walls.Add({V(0,Side*1130,53),V(1560,10,53)});
        Walls.Add({V(Side*1550,0,55),V(18,1190,55)});
        for(int I=-11;I<=11;++I)
        {
            V Q(1550*Side,I*100.,0);
            M.Box(Q+Up(54),V(9,8,54),Wood);
            M.Gem(Q+Up(110),V(14,14,15),Brass,5);
        }
        M.Box(V(1550*Side,0,94),V(12,1130,7),Beam);
        M.Box(V(1550*Side,0,34),V(8,1130,6),Wood);
        V Screen(-823,Side*505,139);
        M.Box(Screen,V(23,285,139),Wall);
        for(int K=-3;K<=3;++K)
            M.Box(Screen+V(0,K*91,0),V(28,7,139),Beam);
        M.Box(Screen+Up(140),V(34,295,10),Roof);
        M.Box(Screen-Up(124),V(34,295,15),Stone);
        Walls.Add({Screen,V(34,295,150)});
    }
    M.Box(V(1380,0,452),V(45,616,24),Wood);
    M.Box(V(1380,0,485),V(52,656,7),Brass);
    Eaves(M,V(1380,0,503),225,694,170,Roof,true);
    Walls.Add({V(1380,0,512),V(204,657,85)});
    for(int I=-2;I<3;++I) Maple(M,R,V(-2050,I*603,-170),1.8,true);
    const V Post(438,737,0);
    M.Box(Post+Up(87),V(38,178,87),Wall);
    M.Box(Post+Up(179),V(46,185,8),Roof);
    for(int I=-2;I<=2;++I) M.Box(Post+V(0,I*85,88),V(44,6,88),Wood);
    Walls.Add({Post+Up(94),V(46,185,94)});
}

void SlidingGate(FBrush& M)
{
    M.Box(V::ZeroVector,V(14,103,153),Beam);
    for(int J=-4;J<=4;++J) M.Box(V(0,J*22,0),V(16,9,145),Wood);
    for(double Z:{-126.,-80.,80.,126.}) M.Box(Up(Z),V(18,108,6),Brass);
    for(int Sign:{-1,1})
    {
        M.Ellipse(V(19*Sign,0,0),V(0,49,0),Up(49),Brass,8);
        M.Ellipse(V(20*Sign,0,0),V(0,38,0),Up(38),Beam,8);
    }
}
}
