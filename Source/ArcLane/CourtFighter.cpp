#include "CourtMesh.h"

namespace Court
{
FArcBladePose Blade(const FFigure& F)
{
    FArcBladePose Pose;
    const V X=Polar(F.Yaw), Y=Polar(F.Yaw+Tau/4);
    const double T=F.Swing;
    Pose.bOrbit=true;
    Pose.Anchor=F.Foot+Up(112);
    const double Angle=F.Yaw+FMath::DegreesToRadians(76.-152.*FMath::Clamp(T,0.,1.));
    const V D=Polar(Angle);
    Pose.Base=Pose.Anchor+D*60;
    Pose.Tip=Pose.Anchor+D*182;
    // Outside [0,1] these are cosmetic windup and follow-through poses.
    const double Relax=T<0 ? Ease(-T) : Ease(T-1);
    const V Rest=Pose.Anchor+X*23+Y*39-Up(24);
    Pose.Base=FMath::Lerp(Pose.Base,Rest,Relax);
    Pose.Tip=FMath::Lerp(Pose.Tip,Rest+X*80+Y*64-Up(58),Relax);
    return Pose;
}

void Fighter(FBrush& M,const FFigure& F,double Time)
{
    const bool Enemy=F.bEnemy;
    const V X=Polar(F.Yaw), Y=Polar(F.Yaw+Tau/4), Z=Up(1);
    const double Phase=F.Stride;
    const double Walk=F.Move, Hit=F.Flinch;
    const double Twist=F.Swing<0?Ease(1.+F.Swing):1.-Ease(F.Swing-1);
    const double Bounce=5*Walk*FMath::Abs(FMath::Sin(Phase))+FMath::Sin(Time*2.8+F.Index)*1.3;
    const V P=F.Foot;
    const V Hips=P+Up(88+Bounce)-X*(Hit*6);
    const V Neck=Hips+Up(53)+X*(6+9*Walk-27*Hit);
    const V Chest=FMath::Lerp(Hips,Neck,.72);
    const V Head=Neck+Up(15);
    const C Gold=Ink(0xffc76b), Ash=Ink(0x241c30), Paper=Ink(0xffe6b3);
    const C Red=Ink(0xe83725), Lapis=Ink(0x0e3d53);
    const C Silk=Mix(Enemy?Ink(0x8e2934):Ink(0x00968c),Paper,Hit*.76);
    const C Wrap=Enemy?Ink(0xdc502f):Ink(0x65efd3);
    const C Armor=Mix(Enemy?Ink(0x56233b):Lapis,Gold,Hit*.76);
    const C Shadow=Ink(0x38364e);
    M.Ellipse(P+Up(1.45)-V(56,23,0),V(91,31,0),V(-9,24,0),Ink(0x4b475f));
    M.Ellipse(P+Up(1.6),X*32,Y*44,Shadow);
    for(double Sign:{-1.,1.})
    {
        const double Step=Sign*Walk*FMath::Sin(Phase);
        const double Rise=Walk*FMath::Max(0.,Sign*FMath::Cos(Phase));
        const V Hip=Hips+Y*Sign*10;
        const V Ankle=P+Y*Sign*19+X*(Step*37+Sign*10)+Up(9+Rise*25);
        const V Knee=FMath::Lerp(Ankle,Hip,.48)+X*(11+17*Rise)+Y*Sign*4;
        M.Block(Ankle+X*5,X*14,Y*7,Z*7,Ash);
        M.Block(Ankle+X*5-Up(6),X*15,Y*7.5,Z*1.4,Gold);
        M.Rod(Ankle,Knee,6,9,Armor,7);
        M.Rod(Hip,Knee,13,12,Armor,7);
        M.Rod(Knee,FMath::Lerp(Knee,Ankle,.18),11,10,Silk,7);
        for (double K:{.23,.33,.43}) M.Rod(FMath::Lerp(Ankle,Knee,K),FMath::Lerp(Ankle,Knee,K+.055),8,8,Gold,7);
        M.Gem(Knee+X*6,V(8,9,10),Armor);
        const V Tail=Hips-X*(18+Walk*18)+Y*(24*Sign)-Up(37);
        M.Quad(Hips+X*16+Y*16*Sign,Hips-X*14+Y*16*Sign,Tail,Knee+Y*Sign*12+X*9,Silk,Armor,Armor,Silk);
    }
    M.Rod(Hips-Up(4),Chest,19,26,Silk,8);
    M.Rod(Chest,Neck,26,15,Silk,8);
    M.Rod(Hips,Hips+Up(11),22,22,Ash,10);
    M.Rod(Hips+Up(4),Hips+Up(7),23,23,Gold,10);
    M.Rod(Neck,Head,10,11,Ash,8);
    M.Rod(Head-Up(11),Head+Up(9),12,15,Enemy?Paper:Ash,9);
    M.Rod(Head+Up(9),Head+Up(15),15,9,Ash,9);
    M.Block(Head+X*12+Up(1),X*3,Y*10,Z*3,Ash);
    for(double Sign:{-1.,1.})
    {
        const V Sh=Chest+Y*22*Sign+Up(6);
        V Hand=Hips+Y*31*Sign+X*(17-Sign*Walk*31*FMath::Sin(Phase))+Up(5);
        if(!Enemy && Sign>0)
        {
            const FArcBladePose Pose=Blade(F);
            Hand=Pose.Base-(Pose.Tip-Pose.Base).GetSafeNormal()*11;
        }
        if(!Enemy && Sign<0) Hand+=X*(-28*Twist)-Y*20*Twist+Up(12*Twist);
        if(Enemy) Hand+=X*17+Up(19+5*FMath::Sin(Time*2.+Sign));
        const V Elbow=FMath::Lerp(Sh,Hand,.55)+Y*Sign*12-Up(14);
        M.Rod(Sh,Elbow,12,10,Silk);
        M.Rod(Elbow,Hand,9,6,Ash);
        M.Rod(FMath::Lerp(Elbow,Hand,.36),FMath::Lerp(Elbow,Hand,.84),10,8,Armor);
        M.Rod(FMath::Lerp(Elbow,Hand,.80),FMath::Lerp(Elbow,Hand,.87),9,9,Gold);
        M.Gem(Hand,V(7,7,8),Ash);
        for(int J=0;J<3;++J)
        {
            const V Pad=Sh+Y*Sign*(4+J*3)+Up(7-J*6);
            M.Block(Pad,X*15,Y*8,Z*3.8,Armor);
            M.Block(Pad+Up(2.6),X*15.5,Y*8.5,Z*.9,J==0?Gold:Wrap);
        }
        M.Block(Head+X*15+Y*Sign*5+Up(2),X*1,Y*3,Z*1.2,Enemy?Red:Wrap);
    }
    if (Enemy)
    {
        for(int S:{-1,1})
            M.Rod(Head+Y*S*10+Up(7),Head+Y*S*19+Up(31)+X*6,6,0,Gold,6);
        M.Rod(Neck-Up(6),Neck+Up(4),21,18,Armor);
        for(int I=0;I<3;++I) M.Block(Chest+X*23-Up(I*8),X*3,Y*(15-I),Z*3,Wrap);
        if(F.bShield)
        {
            const V Shield=P+X*51+Up(111);
            M.Rod(Shield-X*4,Shield+X*4,45,45,Armor,12);
            M.Rod(Shield+X*5,Shield+X*6,41,41,Gold,12);
            M.Rod(Shield+X*6,Shield+X*7,35,35,Ash,12);
            M.Rod(Shield+X*7,Shield+X*13,23,4,Gold,6);
        }
        return;
    }

    // Woven rain hat, split coat and two independently animated silk ribbons.
    M.Rod(Head+Up(10),Head+Up(13),37,37,Gold,20);
    M.Rod(Head+Up(13),Head+Up(29),37,6,Ink(0xbf713a),20);
    M.Rod(Head+Up(25),Head+Up(31),11,6,Armor,12);
    for(int I=0;I<16;++I)
        M.Rod(Head+Polar(I*Tau/16,36)+Up(13),Head+Polar(I*Tau/16,10)+Up(27),.6,.6,Gold,4);
    M.Rod(Neck-Up(5),Neck+Up(8),21,17,Red,10);
    for(int S:{-1,1})
    {
        V Prev=Neck-X*10+Y*S*6;
        V OldH=Up(7);
        for(int I=1;I<=13;++I)
        {
            const double T=I/13.;
            const V Next=Neck-X*(10+T*(103+S*23))+Y*(S*(5+T*19)+T*16*FMath::Sin(T*7-Time*6))
                +Up(T*(-52+Walk*57)+T*10*FMath::Sin(Time*5-T*8+S));
            const V H=Up(7.-5.*T)+Y*(T*4*FMath::Sin(I*.7-Time*3));
            M.Quad(Prev+OldH,Next+H,Next-H,Prev-OldH,Red,Red,Ink(0xa51928),Ink(0xa51928));
            M.Quad(Prev+OldH,Next+H,Next+H*.83,Prev+OldH*.83,Gold);
            Prev=Next; OldH=H;
        }
        const V Back=Chest-X*24;
        const V Tail=Hips-X*(39+Walk*32)+Y*S*30-Up(43-Walk*15+FMath::Sin(Time*3)*5);
        M.Quad(Back,Back+Y*S*19,Tail,Tail-Y*S*26,Silk,Armor,Armor,Silk);
        M.Rod(Back+Y*S*19,Tail,1.2,1.2,Gold,4);
    }
    M.Gem(Chest-X*27,V(4,8,10),Gold);
    const FArcBladePose Pose=Blade(F);
    const V D=(Pose.Tip-Pose.Base).GetSafeNormal();
    const V Side=(D^Z).GetSafeNormal();
    M.Rod(Pose.Base-D*31,Pose.Base,3.3,3.3,Ash);
    M.Rod(Pose.Base-D*32,Pose.Base-D*28,4,4,Gold);
    M.Rod(Pose.Base-D*3,Pose.Base,11,11,Gold,8);
    M.Quad(Pose.Base-Up(3.4),Pose.Tip-D*15-Up(2),Pose.Tip,Pose.Base+Up(3.4),Ink(0x93e9ff));
    M.Tri(Pose.Base+Side*1.6,Pose.Tip,Pose.Base-Up(3.4),Paper);
    M.Rod(Pose.Base+Up(2),Pose.Tip,1.25,.6,Ink(0xecffff),5);
    if(F.Swing>0. && F.Swing<1.35)
    {
        const double HeadT=FMath::Min(1.,F.Swing), TailT=FMath::Max(0.,F.Swing-.36);
        auto Arc=[&](double T,double Radius){return Pose.Anchor+Polar(F.Yaw+FMath::DegreesToRadians(76.-152.*T),Radius);};
        for(int I=0;I<26;++I)
        {
            const double T=FMath::Lerp(TailT,HeadT,I/26.), U=FMath::Lerp(TailT,HeadT,(I+1.)/26.);
            const double Width=(I+1)*1.55;
            M.Quad(Arc(T,181),Arc(U,181),Arc(U,181-Width),Arc(T,181-Width),Paper,Ink(0xf7ffff),Wrap,Wrap);
            M.Quad(Arc(T,189),Arc(U,189),Arc(U,186),Arc(T,186),Wrap);
            if(I%4) M.Tri(Arc(T,165-Width),Arc(U,165-Width),Arc(U,151-Width),Paper);
        }
    }
}

void Particles(FBrush& M,double Time,const TArray<FBurst>& Sparks)
{
    for(int I=0;I<210;++I)
    {
        const double T=Time+I*14.387;
        const V P(FMath::Fmod(T*58,2850.)-1425.,1020*FMath::Sin(T*.064)+44*FMath::Cos(T*1.3),
            770.-FMath::Fmod(T*41,765.)+13*FMath::Sin(T*2));
        M.Tri(P,P+Polar(4*T,8)+Up(3),P+Polar(4*T+1.6,5)-Up(4),Ink(I%2 ? 0xff9440 : 0xfec870));
    }
    for(const FBurst& S:Sparks)
    {
        const double T=S.Age;
        const C Tint=Ink(S.bBlock?0x88e9ff:0xff9c31);
        for(int J=0;J<33;++J)
        {
            const V Dir=Polar(J*2.4,128+72*(J%5))+Up(120+129*(J%7)-430);
            const V A=S.Point+Dir*T-Up(740*T*T);
            if(A.Z<1) continue;
            M.Tri(A,A-Dir*(.075-T*.19)+Up(5),A-Dir*(.075-T*.19)-Up(4),Ink(0xfffeed),Tint,Tint);
        }
    }
}
}
