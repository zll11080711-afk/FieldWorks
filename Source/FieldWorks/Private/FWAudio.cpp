#include "FWTerminal.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "FGGameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"

namespace FieldAudio
{
constexpr int32 Rate=24000;
enum ECue : uint8 {Slew,Brake,Slide,Latch,Bank,Run,Impulse,Purge,Count};

// The pak holds eight small mono files. Read only on the game thread, once per cue.
const TArray<uint8>& Samples(ECue Cue)
{
    static const TCHAR* Names[]={TEXT("slew"),TEXT("brake"),TEXT("slide"),TEXT("latch"),
        TEXT("bank"),TEXT("run"),TEXT("impulse"),TEXT("purge")};
    static TArray<uint8> Cache[Count];
    static bool Attempted[Count]={};
    auto& Bytes=Cache[Cue];
    if(!Attempted[Cue])
    {
        Attempted[Cue]=true;
        const FString Name=FString(Names[Cue])+TEXT(".s16le");
        const FString File=FPaths::ProjectDir()/TEXT("Mods/FieldWorks/Resources/Audio")/Name;
        if(!FFileHelper::LoadFileToArray(Bytes,*File) || Bytes.Num()<2048 || Bytes.Num()%2)
        {
            Bytes.Reset();
            UE_LOG(LogTemp,Warning,TEXT("FieldWorks missing or corrupt audio %s"),*Name);
        }
    }
    return Bytes;
}
float Level()
{
    float Gain=.52f;
    if(const UFGGameUserSettings* Settings=UFGGameUserSettings::GetFGGameUserSettings(); Settings && Settings->HasInitialized())
    {
        const FVariant Master=Settings->GetOptionValue(TEXT("RTPC.Menu_Volume_Master"),FVariant(1.f));
        if(Master.GetType()==EVariantTypes::Float)Gain*=FMath::Clamp(Master.GetValue<float>(),0.f,1.f);
    }
    return Gain;
}
}
void AFWTerminal::StopAudio()
{
    for(auto& V:Voices)if(auto* AC=V.Output.Get())AC->Stop();
    Voices.Reset();bHadAudio=false;bHadMotion=false;
}
void AFWTerminal::UpdateAudio(double Time,bool Near,const FVector& Eye)
{
    using namespace FieldAudio;
    UWorld* World=GetWorld();
    if(!Near || !World || !World->AllowAudioPlayback() || FVector::DistSquared(Eye,GetActorLocation())>FMath::Square(13400.))
    {
        if(bHadAudio || !Voices.IsEmpty())StopAudio();
        return;
    }
    const bool Powered=Running();
    const bool MotorOn=bMoving && Powered && !(bDeepSpace && bStop);
    const bool Starting=MotorOn && (!bHadMotion || SlewTime<LastSlew);
    const FRotator Axis(Elevation,-Bearing,0),Deck(0,-Bearing,0);
    for(int32 I=Voices.Num()-1;I>=0;--I)
    {
        auto& V=Voices[I];
        auto* AC=V.Output.Get();
        if(!AC || Time>=V.EndAt || (V.Motor && (Starting || !MotorOn)))
        {
            if(AC)AC->FadeOut(V.Motor?.075f:.022f,0.f);
            Voices.RemoveAtSwap(I);
        }
    }
    auto Cue=[this,World,Time](ECue Id,FVector Local,double Missed=0.)
    {
        if(Voices.Num()>=8 || !bHadAudio)return;
        const float Gain=Level();
        if(Gain<.001f)return;
        const auto& Data=Samples(Id);
        const int32 StartByte=FMath::Max(0,FMath::RoundToInt(Missed*Rate))*2;
        const int32 Length=Data.Num()-StartByte;
        if(Length<1024)return;
        const float Seconds=float(Length)/float(2*Rate);
        auto* Stream=NewObject<USoundWaveProcedural>();
        Stream->SetSampleRate(Rate);Stream->NumChannels=1;Stream->Duration=Seconds;Stream->bLooping=false;
        Stream->QueueAudio(Data.GetData()+StartByte,Length);
        auto* Radius=NewObject<USoundAttenuation>(Stream);
        auto& Falloff=Radius->Attenuation;
        Falloff.bAttenuate=true;Falloff.bSpatialize=true;
        Falloff.AttenuationShapeExtents=FVector(1460.,0.,0.);
        Falloff.FalloffDistance=Id==Impulse?11300.f:6750.f;
        const FVector Source=GetActorTransform().TransformPosition(Local);
        if(auto* AC=UGameplayStatics::SpawnSoundAtLocation(World,Stream,Source,FRotator::ZeroRotator,Gain,1.f,0.f,Radius))
        {
            auto& V=Voices.AddDefaulted_GetRef();
            V.Output=AC;V.EndAt=Time+Seconds+.048;V.Motor=Id==Slew;
        }
    };
    const FVector Race(0.,0.,293.);
    if(Starting)Cue(Slew,Race,SlewTime);
    if(bHadMotion && !MotorOn && Powered)Cue(Brake,Race);
    bHadMotion=MotorOn;LastSlew=SlewTime;
    for(int32 Side=0;Side<2;++Side)
    {
        const bool Left=Side==0;
        const double Q=ChargeFor(Left,true),Age=Left?OpenLeft:OpenRight;
        const FVector Pivot=Deck.RotateVector(FVector(0.,Left?-FWPlan::RailY:FWPlan::RailY,FWPlan::RailZ));
        const double Prior=LastCharge[Side],Elapsed=LastAge[Side];
        if(Powered)
        {
            if(Prior<.671 && Q>=.671)Cue(Slide,Pivot*.5+FVector(0,0,FWPlan::RailZ*.5),(Q-.671)*4.);
            if(Prior<.72 && Q>=.72)Cue(Bank,Pivot+Axis.Vector()*437.,(Q-.72)*4.);
            if(Prior<.774 && Q>=.774)Cue(Latch,Pivot,(Q-.774)*4.);
        }
        if(Age<Elapsed && Age<.4)Cue(FieldAudio::Run,Pivot,Age);
        // The carrier has a finite travel time. Never play the muzzle transient at the breech.
        if(Elapsed<.636 && Age>=.636)Cue(Impulse,Pivot+Axis.Vector()*1584.6,Age-.636);
        if(Elapsed<FWPlan::PurgeStart && Age>=FWPlan::PurgeStart)
        {
            const double Mid=.5*(FWPlan::VentX(0)+FWPlan::VentX(1));
            Cue(Purge,Pivot+Axis.RotateVector(FVector(Mid,0.,FWPlan::VentZ)),Age-FWPlan::PurgeStart);
        }
        LastAge[Side]=Age;LastCharge[Side]=Q;
    }
    bHadAudio=true;
}
