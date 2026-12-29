#pragma once
// HeliSharp Rotor and InflowModel, adapted from the PCFS C# fork.
// Apache-2.0. Native RK4, fixed-size flap solve and bounded state recovery.
#include "src/simulation/dynamics/dynamics.h"
#include "blade_sections.h"
namespace dyn
{
struct HubLoad
{
    V force, moment;
    double shaft = 0;
};
struct Rotor
{
    double R, B, R0, c, k, a, cl0, cd0, e, theta_beta, I_beta, k_beta, designRPM, inertia, ratio;
    int blades;
    BladeModel blade;
    // Optional moving equilibrium for axial induced flow. Baseline remains unchanged.
    double trackFlow=0;
    double configuredBlades=0,flapDynamics=0,hubModel=0;
    // Mean, sine and cosine amplitudes in rotor axes. Rates in rad/s and rad/s^2.
    V flapRate{},flapAccel{};
    bool flapReady=false;
    // Harmonics are ordered mean, sine, cosine. Reverse by negating sn.
    static V flapAxes(V v,double cs,double sn){
        return {v.x,v.y*cs-v.z*sn,v.z*cs+v.y*sn};
    }
    double hubSpring(double omega) const {
        if(!hubModel)return I_beta*square(omega)*3*e/(1-e);
        // Equivalent articulated rotor, N/2 times the blade spring (NASA NDARC).
        return .5*blades*(I_beta*square(omega)*1.5*e/(1-e)+k_beta);
    }
    void resetFlap(){
        flapRate=flapAccel={};
        flapReady=false;
    }
    // Coordinates and pitch follow the wind-axis harmonics in the analytical model.
#include "blade_integral.inl"
    bool cyclic, dynamic;
    V mount;
    Q frame;
    double coning = 0; // last solved mean flap angle, radians, for rendering
    double collective = 0, lon = 0, lat = 0, turn = 0;
    double CT = 0, bc = 0, bs = 0, reference = 0, base = 0, state = 0;
    bool trim = true;
    int rejected = 0;
    HubLoad load{};
    static double square(double x)
    {
        return x * x;
    }
    static double powi(double x, int i)
    {
        double y = x * x;
        return i == 2 ? y : i == 3 ? y * x : i == 4 ? y * y : y * y * x;
    }
    double steady(double mu, double z, double height) const
    {
#include "third_party/helisharp/inflow.inc"
        if (abs(CT) < 1e-12 || height <= .1 * R)
            return 0;
        double factor = sqrt(abs(CT) / (2 - 3 * mu * mu));
        double x = clamp(mu / factor, 0., 10.), y = clamp(z / factor, -10., 2.4);
        int i = 0, j = 0;
        while (i < 17 && x > lambdaX[i + 1])
            ++i;
        while (j < 30 && y < lambdaZ[j + 1])
            ++j;
        double u = (x - lambdaX[i]) / (lambdaX[i + 1] - lambdaX[i]);
        auto row = [&](int n) { return std::lerp(lambdaTable[n][i], lambdaTable[n][i + 1], u); };
        double v = -factor * std::lerp(row(j), row(j + 1), (y - lambdaZ[j]) / (lambdaZ[j + 1] - lambdaZ[j]));
        return v * (1 - square(R / height) / 16 / (1 + square(mu / v)));
    }
    double flow(double dt, double mu, double z, double omega)
    {
        // The map uses |CT|. Mirror the axial coordinate and induced
        // velocity for negative thrust, including at low-pitch run-up.
        auto equilibrium = [&] {
            return trackFlow && CT < 0 ? steady(mu,-z,1000) : -steady(mu,z,1000);
        };
        auto reset = [&] {
            base = equilibrium();
            reference = CT;
            state = 0;
            trim = false;
        };
        if (trim)
            reset();
        if(trackFlow){
            // Use the existing out-of-ground-effect map and the local inflow
            // relaxation rate. Ground effect is applied separately to CT.
            double target=equilibrium(),l=target-z;
            double rate=2*(mu*mu+l*(l+target))/max(1e-10,hypot(mu,l));
            // The normal-flow derivative can go negative in reversed flow.
            // Continue with its axial limit as l approaches zero from above
            // (2 * |target|) as a numerical floor, so the map still converges.
            double fraction=-expm1(-dt*max(2*abs(target),rate)*3*pi*omega/8);
            double induced=std::lerp(base+state,target,fraction);
            base=target;state=induced-target;reference=CT;
            return -induced;
        }
        double l = base + state - z;
        double rate = 2 * (mu * mu + l * (l + base)) / max(1e-10, hypot(mu, l));
        auto slope = [&](double y) { return dt * (CT - reference - rate * y) * 3 * pi * omega / 8; };
        double a1 = slope(state), a2 = slope(state + a1 * .5), a3 = slope(state + a2 * .5), a4 = slope(state + a3);
        state += (a1 + 2 * a2 + 2 * a3 + a4) / 6;
        if (base + state < 0)
        {
            reset();
            return 0;
        }
        return -(base + state);
    }
    // Inputs and loads are local forward, right, down. Control angles are degrees.
    HubLoad update(double dt, double rho, double height, double Omega, V velocity, V rates)
    {
        coning = 0;
        blade.stats={};
        if(blade.capture)blade.samples.clear();
        auto reject = [&] {
            ++rejected;
            trim = true;
            resetFlap();
            CT = bc = bs = state = blade.lastCone = 0;
            return load = HubLoad{};
        };
        if (Omega < max(1., .15 * designRPM * pi / 30) || rho < 1e-9)
        {
            trim = true;
            resetFlap();
            CT = bc = bs = blade.lastCone = 0;
            return load = {};
        }
        double mu_x = hypot(velocity.x, velocity.y) / (Omega * R), mu_z = velocity.z / (Omega * R);
        if (mu_x > .75)
            return reject();
        double psi = atan2(velocity.y, velocity.x), cs = cos(psi), sn = sin(psi);
        double p_w = rates.x * cs + rates.y * sn, q_w = rates.y * cs - rates.x * sn;
        double theta_0 = collective * pi / 180, theta_sinw = cyclic ? (lat * sn + lon * cs) * pi / 180 : 0,
               theta_cosw = cyclic ? (lat * cs - lon * sn) * pi / 180 : 0;
        // Preserve the original analytical seed. Stateful harmonics require the
        // inverse of the wind-to-hub rotation, even at very small airspeeds.
        auto wind=[&](V v){return flapAxes(v,cs,-sn);};
        auto initial=flapDynamics?wind({blade.lastCone,bs,bc}):flapAxes({blade.lastCone,bs,bc},cs,sn);
        double beta_cosw=initial.z,beta_sinw=initial.y,beta_0=initial.x;
        double sigma = blades * c / (pi * R), Gamma = rho * a * c * powi(R, 4) * (powi(B, 4) - powi(R0, 4)) / I_beta;
        double k2 = 1 + 1.5 * e / (1 - e), lambda_beta = sqrt(k2 + k_beta / (Omega * Omega * I_beta));
        double lambda_i0 = 0, E_x = 0;
        V integrated{};
        V oldFlap=initial;
        bool advancing=flapDynamics&&flapReady&&dt>0;
        double d=advancing?2/(dt*Omega):0;
        V rateBias{},accelBias{};
        if(advancing){
            V oldRate=wind(flapRate)*(1/Omega);
            rateBias=oldRate*(-1);
            accelBias=oldRate*(-2*d)-wind(flapAccel)*(1/square(Omega));
        }
        for (int iteration = 0; iteration < 24; iteration++)
        {
            double old = CT, oldBeta = beta_cosw;
            bool transient = dynamic && abs(CT) > 1e-8;
            lambda_i0 = transient ? flow(dt, mu_x, mu_z, Omega) : steady(mu_x, mu_z, height);
            double skew = atan(mu_x / max(.08, abs(mu_z + lambda_i0 - beta_cosw * mu_x)));
            E_x = 15 * pi / 32 * tan(skew * .5);
            if(blade.mode){
                V flap{beta_0,beta_sinw,beta_cosw};
                if(!integrateBlade(mu_x,mu_z,Omega,p_w/Omega,q_w/Omega,theta_0,theta_sinw,theta_cosw,
                                   lambda_i0,E_x,Gamma,k2,square(lambda_beta),sigma,flap,integrated,oldFlap,d,rateBias,accelBias))
                    return reject();
                beta_0=flap.x;beta_sinw=flap.y;beta_cosw=flap.z;
                blade.lastCone=beta_0;
            }else{
#include "third_party/helisharp/flap.inc"
            V first{b0b0, b0bs, b0bc}, second{bsb0, bsbs, bsbc}, third{bcb0, bcbs, bcbc};
            double det = first.dot(second.cross(third));
            if (abs(det) < 1e-14)
                return reject();
            V beta =
                (second.cross(third) * rhs.x + third.cross(first) * rhs.y + first.cross(second) * rhs.z) * (1 / det);
            beta_0 = beta.x;
            beta_sinw = cyclic ? beta.y : 0;
            beta_cosw = cyclic ? beta.z : 0;
#include "third_party/helisharp/thrust.inc"
            }
            if (transient && abs(lambda_i0) > 1e-5)
            {
                CT /= max(.05, 1 - square(R / max(height, .1 * R)) / 16 / (1 + square(mu_x / lambda_i0)));
                break;
            }
            if (abs(CT - old) + abs(beta_cosw - oldBeta) < 1e-5)
                break;
        }
        auto local=[&](V v){return flapAxes(v,cs,sn);};
        V finalFlap=local({beta_0,beta_sinw,beta_cosw});
        bs=finalFlap.y;
        bc=finalFlap.z;
        if(flapDynamics){
            if(advancing){
                V change=V{beta_0,beta_sinw,beta_cosw}-oldFlap;
                flapRate=local(change*d+rateBias)*Omega;
                flapAccel=local(change*square(d)+accelBias)*square(Omega);
            }
            flapReady=true;
        }
        if(!blade.mode){
#include "third_party/helisharp/loads.inc"
            integrated={CQ,CH,CY};
        }
        double CQ=integrated.x,CH=integrated.y,CY=integrated.z;
        double scale = rho * pi * R * R * square(Omega * R), T = CT * scale, Qa = CQ * scale * R;
        double fx = sin(bc) * cos(bs), fy = -cos(bc) * sin(bs), fz = -cos(bc) * cos(bs);
        double stiffness = -hubSpring(Omega);
        HubLoad result{{scale * (-CH * cs - CY * sn) + T * fx, scale * (-CH * sn + CY * cs) + T * fy, T * fz},
                       {stiffness * bs - Qa * fx, stiffness * bc - Qa * fy, -Qa * fz},
                       -Qa * fz};
        if (!std::isfinite(result.force.length() + result.moment.length()))
            return reject();
        if(std::isfinite(beta_0))coning=beta_0;
        return load = result;
    }
};
} // namespace dyn
