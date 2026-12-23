// Small deterministic parts shared by the simulation and the headless test.
#pragma once
#include <algorithm>
#include <cmath>
namespace FWPlan
{
inline constexpr int SolidBatch=50,FluidBatch=25000,Slots=16,Tank=Slots*FluidBatch;
inline constexpr int ShellLimit=12,FeedLimit=800;
inline constexpr double Interval=2.,Recharge=4.,LoadTime=12.60,ClearTime=.70;
// Never expand ordinary routes when adding a new launch profile.
inline constexpr double MinPitch=8.,FreightPitch=50.,MaxPitch=70.;
struct DeepSpaceProfile
{
    double Pitch,ChargeSeconds,ShotInterval,FlightSeconds;
    int Megawatts;
};
// Exactly three 1.8 m shelf pitches between passes. New missions need
// their own whitelist, consumption and completion rule, not a null port.
inline constexpr DeepSpaceProfile Disposal{70.,12.,6.,4.2,200};
static_assert(Disposal.Pitch<=MaxPitch && Disposal.ShotInterval==3.*Interval &&
              Disposal.ChargeSeconds==2.*Disposal.ShotInterval &&
              Disposal.ChargeSeconds<=LoadTime && Disposal.FlightSeconds<Disposal.ShotInterval);
inline constexpr double Pi=3.14159265358979323846;
inline double Unit(double U){return std::clamp(U,0.,1.);}
inline double Smooth(double U){U=Unit(U);return U*U*(3.-2.*U);}
inline double Phase(double Value,double A,double B){return Smooth((Value-A)/(B-A));}
inline double Wrap(double Angle){return Angle-360.*std::floor((Angle+180.)/360.);}
inline int FreeSlots(bool Fluid,int Batches,int Litres,int Committed)
{
    return std::max(0,(Fluid?(Tank-Litres)/FluidBatch:Slots-Batches)-Committed);
}
// Orders are in whole cubes. Partial stock and every inbound manifest count.
inline int MissingCubes(int Target,int Stored,int Booked,int Batch)
{
    if(Batch<=0)return 0;
    return std::max(0,(std::clamp(Target,1,Slots)*Batch-std::max(0,Stored))/Batch-std::max(0,Booked));
}
struct Need
{
    int Missing=0;
    int Target=1;
    double DistanceSquared=0.;
};
inline bool MoreUrgent(const Need& A,const Need& B)
{
    // Prefer the largest proportional deficit, then more missing cubes, then proximity.
    int Cross=A.Missing*B.Target-B.Missing*A.Target;
    if(Cross)return Cross>0;
    if(A.Missing!=B.Missing)return A.Missing>B.Missing;
    return A.DistanceSquared<B.DistanceSquared;
}
inline int Quota(bool Paired,int Ready,int Free)
{
    return std::max(0,std::min(Paired?2:1,std::min(Ready,Free)));
}
// Pending pairs never reserve space for missing cargo. A future partner may
// use the same receiver as long as it is still on the route and available.
inline bool FinishPair(bool Paired,bool Waiting,int Last,bool Available)
{
    return Paired && Waiting && Last>=0 && Available;
}
// Last is the last successful station for this material; -1 when new or removed.
template<class Check> int Next(int Count,int Last,const Check& Eligible)
{
    if(Count<1)return -1;
    for(int i=0;i<Count;++i)
    {
        const int N=(Last+1+i)%Count;
        if(Eligible(N))return N;
    }
    return -1;
}
// One slewing ring, two rigid parallel trunnions. Local positive yaw is port.
struct Aim { double Mid=90.,Elevation=18.; };
inline Aim Solve(double Azimuth,double Pitch)
{
    return {Wrap(Azimuth),std::clamp(Pitch,MinPitch,MaxPitch)};
}
inline constexpr double Preload=.182,Settle=.347;
inline double Slew(const Aim& From,const Aim& To)
{
    const double SpeedTime=std::max(std::abs(Wrap(To.Mid-From.Mid))/27.,std::abs(To.Elevation-From.Elevation)/15.);
    return SpeedTime<1.e-7?0.:Preload+std::max(.31,SpeedTime)+Settle;
}
inline Aim Travel(const Aim& A,const Aim& B,double Progress)
{
    const double Duration=Slew(A,B);
    if(Duration==0. || Progress>=1.)return B;
    const double T=Duration*Unit(Progress);
    const double Q=Phase(T,Preload,Duration-Settle);
    const double Age=std::max(0.,T-(Duration-Settle));
    const double Ring=(1.-Phase(Age,0.,Settle))*std::cos(7.5*Age);
    auto Swing=[&](double Delta,double Max)
    {
        const double Drift=std::clamp(Delta*.032,-Max,Max);
        return (Delta+Drift)*Q+Drift*(Ring-1.);
    };
    // Taper hydraulic overrun near either hard stop, so that a skyward
    // shot seats smoothly at 70 degrees without clipping the curve.
    const double Ceiling=std::max({FreightPitch,A.Elevation,B.Elevation});
    const double Margin=B.Elevation>A.Elevation?Ceiling-B.Elevation:B.Elevation-MinPitch;
    return Solve(A.Mid+Swing(Wrap(B.Mid-A.Mid),1.12),
                 A.Elevation+Swing(B.Elevation-A.Elevation,std::clamp(Margin,0.,.47)));
}
inline double PitchFor(double HorizontalCm,double RiseCm)
{
    const double Base=16.+std::min(HorizontalCm/15000.,18.);
    const double Required=std::atan2(RiseCm,std::max(1.,HorizontalCm))*180./Pi;
    return std::clamp(Base+Required*.74,MinPitch,FreightPitch);
}
inline double TrayPitch(double Age,double BarrelPitch)
{
    return BarrelPitch*(Phase(Age,-1.02,-.16)-Phase(Age,.41,1.35));
}
inline constexpr int Shelves=9;
inline constexpr double RailY=358.,RailZ=942.,RamY=642.,DriveAxis=131.,Radius=69.,Spacing=180.,Lift=90.,Bottom=89.;
inline constexpr double Up=Shelves*Spacing/2.-Pi*Radius,Top=Bottom+Up;
inline constexpr double Transfer=-3.45,Entry=Transfer-(Top-100.)/Lift,BeltSpeed=800./(LoadTime+Entry-.11);
inline constexpr double PinionXY=864./1.4142135623730950488;
inline double PinionYaw(double MountYaw){return Wrap(-11.25-5.*MountYaw);}
struct Pair{double Y,Z;};
inline Pair Plate(double Seconds,int Index)
{
    double S=(Seconds-Entry)*Lift+100.-Bottom+Index*Spacing;
    S-=std::floor(S/(Shelves*Spacing))*Shelves*Spacing;
    if(S<Up)return {DriveAxis-Radius,Bottom+S};
    S-=Up;
    if(S<Pi*Radius)return {DriveAxis-Radius*std::cos(S/Radius),Top+Radius*std::sin(S/Radius)};
    S-=Pi*Radius;
    if(S<Up)return {DriveAxis+Radius,Top-S};
    const double A=(S-Up)/Radius;
    return {DriveAxis+Radius*std::cos(A),Bottom-Radius*std::sin(A)};
}
inline Pair Feed(double Age,bool Left)
{
    if(Age<Entry)
    {
        const double D=Entry-Age;
        return {-BeltSpeed*(D>=.22?D-.11:D*D/.44),150.};
    }
    if(Age<Transfer)return {0.,150.+Lift*(Age-Entry)};
    if(Age< -2.12)
    {
        const double U=(Age-Transfer)/(-2.12-Transfer);
        return {0.,Top+50.+(RailZ-50.-Top)*Smooth(U)+Lift*(-2.12-Transfer)*U*(1.-U)*(1.-U)};
    }
    return {(Left?RailY:-RailY)*Phase(Age,-2.12,-1.05),RailZ};
}
inline double Voltage(double Remaining,double Seconds=Recharge){return Unit(1.-Remaining/Seconds);}
inline double Runout(double T){return 3800.*T*T;}
// Speed matches the in-bore movement at ClearTime. After the muzzle,
// continue along the physical axis. There is no ground-target bend.
inline double EscapeRange(double Elapsed)
{
    if(Elapsed<=ClearTime)return Runout(std::max(0.,Elapsed));
    const double T=Elapsed-ClearTime;
    return Runout(ClearTime)+7600.*ClearTime*T+1090.*T*T;
}
// Measured from the trunnion, in cm. The vent and crosshead have separate
// datums so changing elevation never tilts the steam origin off the bore.
inline constexpr double TailEnd=-554.6, HingeX=-438.275, HingePitch=32.325, HingeZ=127.1;
inline constexpr int LidCount=4;
inline constexpr double BufferStroke=48., RailForward=108.;
inline constexpr double PurgeStart=.795, PurgeDuration=1.075, LeafDelay=.041;
// Outlets are at the free edges of leaves 0 and 2. Both lie above the
// swept vane at 26 degrees. Local +Z slowly yields to ambient up.
inline constexpr double VentX(int Stream){return HingeX+28.275+2.*HingePitch*Stream;}
inline constexpr double VentZ=HingeZ+15.9;
inline constexpr double VentStart(int Stream){return PurgeStart+2.*LeafDelay*Stream;}
inline double Louvre(double Age,int Leaf)
{
    const double T=Age-LeafDelay*Leaf;
    return 26.*(Phase(T,.593,.793)-Phase(T,1.703,2.228));
}
struct Cycle{double Extension,Lock,Front,Flash,Latch,Heat,Recoil;};
// Mechanical extension in cm. A split rail slides along the four guide rods.
// Age is time since exit command, independent of whether a new load is already queued.
inline Cycle Stroke(double Charge,double Age)
{
    // Compact buffered counterstroke, followed by a slow return. With no
    // waiting load the shoes settle at 78 cm. Only the last charge phase
    // engages the additional 30 cm of clamping travel.
    const double Rest=78.+30.*Phase(Charge,.671,.947);
    const double Compression=BufferStroke*Phase(Age,.547,.728);
    const double Stop=.6*(Phase(Age,.728,.784)-Phase(Age,.784,.857));
    const double Return=(Rest-RailForward+BufferStroke)*Phase(Age,.868,2.168);
    return {RailForward-Compression+Stop+Return,-51.*(Phase(Charge,.58,.946)+1.-Phase(Age,.706,1.32)),
        Unit(Runout(Age)/1610.),1.-Phase(Age,.634,.789),
        89.8*(Phase(Charge,.774,.811)+1.-Phase(Age,.737,1.063)),Phase(Age,.446,.68)-Phase(Age,.68,2.181),
        -Compression+Stop+BufferStroke*Phase(Age,.868,2.168)};
}
// Stationary at both ends of the shell-closing operation.
inline double ClampProgress(double Frame){return Phase(Frame,10.,21.)-Phase(Frame,30.,40.);}
inline double ProbeProgress(double Frame){return Phase(Frame,8.,18.)-Phase(Frame,28.,37.);}
// Each raw batch has a parking site even while the shell is in transit.
// Two staggered layers keep a clear arrival lane through the middle.
// Neighbours drift with independent phase and speed, without exchanging slots.
struct Parking {double X,Y,Z,Pitch,Yaw,Roll;};
inline Parking Drift(int N,double Clock)
{
    const bool High=(N&1)!=0;
    const double Seed=N*2.39996323,T=Clock*(.38+.027*(N%5))+Seed;
    const double Spin=Clock*.073+((N/2)*3%8)*Pi*.25+(High?1.125*Pi:0.);
    const double A=Spin+.093*std::sin(.58*T);
    const double R=(High?435.:285.)+22.*std::cos(T);
    return {R*std::cos(A),R*std::sin(A),(High?695.:484.)+23.*std::cos(T*1.38),
            8.*std::cos(T),N*34.+28.*std::sin(T),6.*std::sin(T)};
}
inline double CaptureBlend(double Elapsed,double FlightTime)
{
    const double Free=std::max(.01,FlightTime-ClearTime);
    const double Ease=std::min(Free*.72,std::max(.92,.48*std::sqrt(Free)));
    return Phase(Elapsed,FlightTime-Ease,FlightTime);
}
// The clock begins at ignition. Leave slack for the last simulation step
// before a fourth round could leave the same gun, even across the map.
inline constexpr double ShortCruise=1.15,ShortMetres=53.,HalfRiseMetres=800.;
inline constexpr double MaxAirborne=3.*Interval-ClearTime-.10;
inline double Cruise(double Metres)
{
    const double Extra=std::max(0.,Metres-ShortMetres);
    return ShortCruise+(MaxAirborne-ShortCruise)*(Extra/(Extra+HalfRiseMetres));
}
// At high speeds give more time to capture. Both curves start tangent to the
// muzzle at unit rate. The faster curve has zero acceleration at the receiver.
// Legacy flights keep their saved duration and the original low-speed curve.
inline double ArcParameter(double T,double AverageSpeed)
{
    T=Unit(T);
    const double S=Phase(AverageSpeed,123.,225.);
    return T+T*T*(1.-T)*(1.+2.*S*T*(1.-T));
}
template<class Vec>
Vec Flight(Vec Start,Vec Direction,Vec End,double Elapsed,double FlightTime)
{
    if(Elapsed<=ClearTime)return Start+Direction*Runout(std::max(0.,Elapsed));
    const Vec P=Start+Direction*Runout(ClearTime);
    const double Time=std::max(.01,FlightTime-ClearTime);
    const Vec A=P+Direction*(7600.*ClearTime*Time/3.);
    Vec Toward=P-End;
    const double Metres=std::sqrt(Toward.X*Toward.X+Toward.Y*Toward.Y)/100.;
    Toward.Z=0.;
    // The approach clears the surrounding projectors before settling in the open well.
    Vec B=End+Toward*std::min(.125,std::max(.042,740./std::max(1.,Metres*100.)));
    B.Z=std::max(P.Z,End.Z)+std::max(1760.,Metres*20.);
    const Vec Chord=End-Start;
    const double MeanMps=.01*std::sqrt(Chord.X*Chord.X+Chord.Y*Chord.Y+Chord.Z*Chord.Z)/Time;
    const double T=ArcParameter((Elapsed-ClearTime)/Time,MeanMps),U=1.-T;
    return P*(U*U*U)+A*(3.*U*U*T)+B*(3.*U*T*T)+End*(T*T*T);
}
}
