#include "ArcLaneMode.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

void ALaneHUD::DrawHUD()
{
    Super::DrawHUD();
    AArcLaneMode* G=GetWorld()->GetAuthGameMode<AArcLaneMode>();
    if(!G || !G->bHud || !G->bReady || !Canvas) return;
    const float S=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    if(S<.01) return;
    const float W=Canvas->SizeX/S,H=Canvas->SizeY/S;
    using Court::Ink;
    const FLinearColor White=Ink(0xfff1d4), Amber=Ink(0xffb451), Mint=Ink(0x73fcdd);
    const FLinearColor Dim(.009f,.017f,.035f,.83f);
    const FLinearColor Cue=G->bNative?Amber:Mint;
    auto Text=[&](FString Str,float X,float Y,float Scale,FLinearColor Col)
    {
        DrawText(Str,Col,X*S,Y*S,GEngine->GetMediumFont(),Scale*S);
    };
    auto Fill=[&](float X,float Y,float A,float B,FLinearColor Color)
    {
        DrawRect(Color,X*S,Y*S,A*S,B*S);
    };
    const TCHAR* Names[]={TEXT(""),TEXT("FREE TRAINING"),TEXT("PILLAR"),TEXT("BLADE  /  15 Hz"),TEXT("SLIDING DOOR"),
        TEXT("CROSSING"),TEXT("LOW WALL"),TEXT("ORBIT")};
    Fill(35,34,350,99,Dim);
    Fill(35,34,4,99,Cue);
    Text(FString::Printf(TEXT("0%d    /    %s"),G->Mode,Names[G->Mode]),55,45,1.4f,White);
    Text(G->bNative?TEXT("SPRING ARM"):TEXT("ARC SIGHT"),55,82,1.1f,Cue);
    Text(FString::Printf(TEXT("%03.0f cm"),G->View.Distance),254,79,1.35f,White);
    Fill(55,113,310,3,Ink(0x465062));
    Fill(55,113,310*G->View.Distance/G->Sight->ArmLength,3,Cue);

    if(G->Mode==3 || G->Mode==1)
    {
        Fill(W-339,34,304,99,Dim);
        Fill(W-39,34,4,99,G->bDiscrete?Amber:Mint);
        Text(G->bDiscrete?TEXT("FRAME SAMPLES"):TEXT("ARC EDGE"),W-319,45,1.33f,G->bDiscrete?Amber:Mint);
        Text(FString::Printf(TEXT("Arc  %d     /     Frame  %d"),G->Count,G->Samples),W-319,84,1.16f,White);
    }
    if(G->Lock>=0)
    {
        const FVector At=Project(G->Guards[G->Lock].Foot+FVector(0,0,215));
        if(At.Z>0) for(float X:{-1.f,1.f}) for(float Y:{-1.f,1.f})
            DrawLine(At.X+X*9*S,At.Y,At.X,At.Y+Y*9*S,Mint,2*S);
    }
    Fill(35,H-77,W-70,44,Dim);
    if(G->Mode==1)
        Text(TEXT("WASD   Move       Mouse   Look       LMB   Slash       Space   Dash       Tab   Lock       C   Camera       B   Hit test       2-7   Trials       H   HUD"),55,H-66,1.01f,White);
    else
        Text(TEXT("1   Free       2   Pillar       3   Strike       4   Door       5   Cross       6   Wall       7   Orbit       C   Camera       B   Hit test       R   Replay       H   HUD"),55,H-66,1.01f,White);
}
