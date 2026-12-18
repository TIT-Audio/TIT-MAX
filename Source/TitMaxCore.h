// TIT MAX - motor del limitador (AGPLv3). Comportamiento copiado de mediciones, sin codigo ajeno.
#pragma once
#include <vector>
#include <deque>
#include <cmath>
#include <algorithm>
#include <cstring>

namespace titmax {

enum Style { Transparent=0, Punchy, Dynamic, Allround, Aggressive, Modern, NumStyles };

// Release medido sobre rafagas de 5-500 ms (2 etapas exponenciales en dB + ventana de sostenido de la etapa lenta): w = peso de la etapa rapida, ms
struct StyleDef { float w, tauFast, tauSlow; float defLookMs; float atkSlow; float hold=0.f; float holdFix=0.f; float susMs=0.f; float tauSLong=0.f; float tcMs=0.f; float dz=0.f; };
static const StyleDef kStyles[NumStyles] = {
    /*Transparent*/ {0.306f, 69.952f, 170.619f, 0.16f, 60.456f, 0.f, 0.f, 5.668f, 1063.88f, 138.291f, 0.286f},
    /*Punchy*/      {0.21f, 53.784f, 367.618f, 0.16f, 67.287f, 0.f, 0.008f, 0.034f, 1376.88f, 155.789f, 0.278f},
    /*Dynamic*/     {0.277f, 25.947f, 67.822f, 0.16f, 7.288f, 0.f, 0.001f, 1.016f, 766.472f, 137.239f, 0.21f},
    /*Allround*/    {0.047f, 577.066f, 164.45f, 0.16f, 38.356f, 0.f, 0.026f, 0.002f, 683.752f, 253.33f, 0.217f},
    /*Aggressive*/  {0.002f, 575.673f, 39.994f, 0.16f, 28.256f, 30.f, 0.388f, 8.011f, 1303.39f, 350.144f, 0.633f},  // + hold adaptativo (max 30 ms): los graves no se modulan
    /*Modern*/      {0.175f, 224.453f, 717.261f, 0.16f, 88.783f, 0.f, 0.007f, 0.206f, 799.549f, 92.018f, 0.32f},
};

struct Params {
    float gainDb = 0, ceilingDb = -0.1f;
    float lookMs = 0.16f, attackMs = 0.f, releaseMs = 0.f; // releaseMs 0 = automatico (valor del estilo)
    int   style = Modern;
    bool  autoRelease = true;
    float upward = 0.f;        // 0..10 dB (compresion ascendente)
    bool  truePeak = true;
    int   osFactor = 4;        // 1,2,4,8,16
    bool  unity = false;       // 1:1  (salida = entrada + GR cancelado)
    bool  delta = false;       // solo lo que quita el limitador
    bool  link = true;         // canales vinculados (true) o independientes
    int   dither = 0;          // 0 off, 1 = 16 bit, 2 = 24 bit
    float tauSLongTest = -1.f, tcTest = -1.f;   // test: release lento tras limitacion sostenida (ms) y su constante de carga (ms)
    float susTest = -1.f;       // test: ventana de sostenido de la etapa lenta (ms); <0 = la del estilo
    float dzTest = -1.f;       // test: zona muerta de la reduccion (dB); <0 = la del estilo
    float hfMs = -1.f;         // test: hold fijo tras limitar (ms); <0 = el del estilo
    float holdMs = 0.f;        // mantiene la ganancia tras un pico (evita modular los graves)
    float cw=-1, ctf=0, cts=0, cas=0; // solo pruebas: sustituye la definicion del estilo
};

// Interpolador sinc con ventana para estimar picos entre muestras (factor N)
class TruePeak {
public:
    void prepare(int N_) {
        N = std::max(1, N_); taps = 64; // semitaps por lado (con 24 se subestimaban los picos entre muestras de señales muy brillantes)
        phase.assign((size_t)N, std::vector<float>(2*taps, 0.f));
        for (int p=0;p<N;++p) for(int k=-taps+1;k<=taps;++k){
            double x = k - (double)p/N; double s = (std::abs(x)<1e-9)?1.0:std::sin(3.14159265358979323846*x)/(3.14159265358979323846*x);
            double T=taps+1; double wv = 0.42+0.5*std::cos(3.14159265358979323846*x/T)+0.08*std::cos(2*3.14159265358979323846*x/T); phase[(size_t)p][(size_t)(k+taps-1)] = (float)(s*wv);
        }
        hist.assign(4*taps,0.f); pos=0;   // buffer doble: la ventana siempre es contigua (sin modulo en el bucle)
    }
    // mete una muestra y devuelve el pico |.| maximo entre esa muestra anterior y la actual (N subpuntos)
    float push(float x) {
        const int T = 2*taps; hist[(size_t)pos] = x; hist[(size_t)(pos+T)] = x; pos = (pos+1)%T;
        float m=0; const float* w = hist.data()+pos;
        for (int p=0;p<N;++p){ const float* h=phase[(size_t)p].data(); float acc=0;
            for (int k=0;k<T;++k) acc += h[k]*w[k];
            m=std::max(m,std::abs(acc)); }
        return m;
    }
    // cambia el factor de sobremuestreo sin borrar el historial (sin saltos)
    void setFactor(int N_) {
        N = std::max(1, N_); phase.assign((size_t)N, std::vector<float>(2*taps, 0.f));
        for (int p=0;p<N;++p) for(int k=-taps+1;k<=taps;++k){
            double x = k - (double)p/N; double sv = (std::abs(x)<1e-9)?1.0:std::sin(3.14159265358979323846*x)/(3.14159265358979323846*x);
            double T=taps+1; double wv = 0.42+0.5*std::cos(3.14159265358979323846*x/T)+0.08*std::cos(2*3.14159265358979323846*x/T); phase[(size_t)p][(size_t)(k+taps-1)] = (float)(sv*wv);
        }
    }
    int latency() const { return taps; }
    int N=1, taps=64; std::vector<std::vector<float>> phase; std::vector<float> hist; int pos=0;
};

class Limiter {
public:
    float maxLookMs = 5.0f;   // lookahead maximo = retardo fijo de este limitador
    void prepare(double sr, int channels) {
        fs=sr; nch=channels; setParams(p); reset();
    }
    // Latencia fija (maxLook + pico real): cambiar lookahead, sobremuestreo o estilo nunca reinicia ni reasigna nada.
    void setParams(const Params& np) {
        p=np;
        if (tps.empty()) { tps.assign((size_t)nch,TruePeak()); for(auto& t:tps) t.prepare(p.truePeak?p.osFactor:1); }
        else if (tps[0].N!=(p.truePeak?p.osFactor:1)) { for(auto& t:tps) t.setFactor(p.truePeak?p.osFactor:1); }
        const int tpLat = tps[0].latency();
        maxLook = std::max(1,(int)std::lround(maxLookMs*0.001*fs));
        look = std::min(maxLook, std::max(1,(int)std::lround(p.lookMs*0.001*fs)));
        total = maxLook + tpLat; // retardo fijo de la senal
        if (delay.empty()||(int)delay[0].size()!=total+1){ delay.assign((size_t)nch,std::vector<float>((size_t)total+1,0.f)); wp=0; }
        if (tbuf.size()!=(size_t)(maxLook+1)) { tbuf.assign((size_t)maxLook+1,1.f); tw=0; }
        if (maHist.size()!=(size_t)(maxLook+1)) { maHist.assign((size_t)maxLook+1,1.f); mh=0; }
        if (gbuf.size()!=(size_t)(maxLook+1)) { gbuf.assign((size_t)maxLook+1,1.f); gw=0; }
        StyleDef s=kStyles[std::clamp(p.style,0,NumStyles-1)];
        if(p.cw>=0){ s.w=p.cw; s.tauFast=p.ctf; s.tauSlow=p.cts; s.atkSlow=p.cas; }
        float scale = (p.releaseMs>0 && !p.autoRelease) ? p.releaseMs/ ((s.w*s.tauFast+(1-s.w)*s.tauSlow)) : 1.f;
        kF = 1.f-std::exp(-1.f/(float)(std::max(0.05f,s.tauFast*scale)*0.001*fs));
        kS = 1.f-std::exp(-1.f/(float)(std::max(0.05f,s.tauSlow*scale)*0.001*fs));
        wFast = s.w;
        kAs = 1.f-std::exp(-1.f/(float)(std::max(0.05f,s.atkSlow*scale)*0.001*fs));
        kAtk = p.attackMs>0 ? std::exp(-1.f/(float)(p.attackMs*0.001*fs)) : 0.f;
        minGap = std::max(4,(int)std::lround(0.0003*fs));
        holdN = (int)std::lround((p.holdMs>0.f ? p.holdMs : (p.cw<0 ? s.hold : 0.f))*0.001*fs);
        dzD = (p.dzTest>=0.f ? p.dzTest : s.dz);
        holdFixN = (int)std::lround((p.hfMs>=0.f ? p.hfMs : s.holdFix)*0.001*fs);
        susN = (int)std::lround((p.susTest>=0.f ? p.susTest : s.susMs)*0.001*fs);
        { const float tl=(p.tauSLongTest>=0.f? p.tauSLongTest : s.tauSLong), tc=(p.tcTest>=0.f? p.tcTest : s.tcMs);
          useLong = tl>0.f && tc>0.f; kSL = 1.f-std::exp(-1.f/(float)(std::max(0.05f,tl*scale)*0.001*fs)); kC = useLong? 1.f-std::exp(-1.f/(float)(tc*0.001*fs)) : 0.f; }
        { const size_t C=(size_t)std::lround(0.1*fs)+16; if(dqV.size()!=C){ dqV.assign(C,0.f); dqI.assign(C,0); dqH=0; dqC=0; } }
        gIn = std::pow(10.f,p.gainDb/20.f); ceil = std::pow(10.f,p.ceilingDb/20.f);
    }
    int latency() const { return total; }
    void reset(){
        for(auto& d:delay) std::fill(d.begin(),d.end(),0.f); std::fill(tbuf.begin(),tbuf.end(),1.f); std::fill(gbuf.begin(),gbuf.end(),1.f); std::fill(maHist.begin(),maHist.end(),1.f);
        wp=0; tw=0; gw=0; mh=0; holdC=0; hfC=0; dqH=dqC=0; dqPos=0; cSus=0.f; sinceEv=sinceStart=gap1=gap2=0; rf=rs=0.f; slow=0.f; ma=1.f; envUp=0.f; upG=0.f; grLast=0.f;
        for(auto& t:tps) t.prepare(t.N);
    }
    float lastGainReductionDb() const { return grLast; }

    // Procesa in-place un bloque (hasta 2 canales). Vinculo de canales: maximo.
    void process(float** x, int n) {
        for (int i=0;i<n;++i) {
            // 1) ganancia + compresion ascendente
            float dry[2]; float peak=0;
            for(int c=0;c<nch;++c){ dry[c]=x[c][i]; }
            float pk=0; for(int c=0;c<nch;++c) pk=std::max(pk,std::abs(dry[c]*gIn));
            float up = upwardGain(pk);
            float s[2]; for(int c=0;c<nch;++c){ s[c]=dry[c]*gIn*up; }
            // 2) pico real (entre muestras)
            for(int c=0;c<nch;++c) peak=std::max(peak,tps[(size_t)c].push(s[c]));
            // 3) retardo de la senal
            float d[2];
            for(int c=0;c<nch;++c){ auto& dl=delay[(size_t)c]; dl[(size_t)wp]=s[c]; int rp=(wp+1)%(int)dl.size(); d[c]=dl[(size_t)rp]; }
            wp=(wp+1)%(int)delay[0].size();
            // 4) ganancia requerida (lineal)
            float t = peak>ceil ? ceil/peak : 1.f;
            // minimo deslizante sobre la ventana de lookahead
            const int NB=(int)tbuf.size();
            tbuf[(size_t)tw]=t; tw=(tw+1)%NB;
            float m=1.f; for(int j=1;j<=look+1;++j) m=std::min(m,tbuf[(size_t)((tw-j+NB*2)%NB)]);   // ventana de lookahead (las ultimas look+1)
            // media movil del minimo -> rampa suave, nunca sobre t
            maHist[(size_t)mh]=m; mh=(mh+1)%NB;
            float sum=0; for(int j=1;j<=look+1;++j) sum+=maHist[(size_t)((mh-j+NB*2)%NB)]; float a=sum/(float)(look+1);
            float aDb = 20.f*std::log10(std::max(a,1e-6f));
            // 5/6) release de dos etapas en dB, siempre <= aDb (el pico nunca pasa)
            float cap = aDb;
            // hold adaptativo: si los picos se repiten con un intervalo regular (graves/tonos), la ganancia se mantiene
            // entre ellos en vez de modularse; con musica irregular el release es el normal (instantaneo)
            ++sinceEv; ++sinceStart;
            if (holdN > 0 && cap < -0.3f && cap <= rf + 0.4f) {
                if (sinceEv > minGap) { gap2 = gap1; gap1 = sinceStart; sinceStart = 0; }
                sinceEv = 0;
                const bool regular = gap2 > 0 && std::abs(gap1-gap2) <= 0.3f*(float)gap2 && gap1 < holdN;
                holdC = regular ? (int)(1.3f*(float)gap1) + 1 : 0;
            }
            if (holdFixN > 0 && cap <= rf + 0.05f) hfC = holdFixN;
            const bool hf = hfC > 0; if (hf) --hfC;
            if (holdC > 0 || hf) { if (holdC > 0) --holdC; rf = std::min(cap, rf); }
            else rf = std::min(cap, rf + (0.f-rf)*kF);
            // etapa lenta: baja con su propio ataque (los golpes cortos no la hunden), sube con su release
            const float capS = slideMax(cap);
            if (capS < rs) rs = rs + (capS-rs)*kAs; else if (hf || holdC > 0) rs = std::min(cap, rs);
            else { const float kk = useLong ? kS + (kSL-kS)*cSus : kS; rs = std::min(0.f, rs + (0.f-rs)*kk); }
            if (useLong) cSus += ((capS < -0.5f ? 1.f : 0.f) - cSus)*kC;
            float gDb = std::min(cap, wFast*rf + (1.f-wFast)*rs);
            if (dzD > 0.f) { float x = -gDb; x = x < dzD ? 0.f : (x < 2.f*dzD ? (x-dzD)*2.f : x); gDb = std::min(cap, -x); }   // sin reduccion residual diminuta entre picos
            float g0 = std::pow(10.f,gDb/20.f);
            grLast = -gDb;
            gbuf[(size_t)gw]=g0; gw=(gw+1)%NB;
            const float g = gbuf[(size_t)((gw-1-(maxLook-look)+NB*2)%NB)];   // la ganancia se retrasa (maxLook-look): la senal siempre sale con el mismo retardo
            // 7) salida
            for(int c=0;c<nch;++c){
                float y = d[c]*g;
                if (p.delta) y = d[c]-y;          // lo que quita el limitador
                else if (p.unity) y = y/ (gIn);   // 1:1: devuelve el nivel de entrada
                x[c][i]=y;
            }
        }
    }
private:
    float upwardGain(float pk){
        if (p.upward<=0.01f) return 1.f;
        float L = 20.f*std::log10(std::max(pk,1e-6f));
        // detector de pico con release lento (aprox.)
        if (L>envUp) envUp=L; else envUp += (L-envUp)*0.0005f;
        float U=p.upward, L0=-9.9f+0.5f*U, w=0.7f+0.135f*U;
        float k = 1.f/(1.f+std::exp((envUp-L0)/w));
        float G = U*k;
        upG += (G-upG)*0.01f;
        return std::pow(10.f,upG/20.f);
    }
    Params p; double fs=48000; int nch=2, look=8, maxLook=240, total=8, wp=0, tw=0, mh=0, gw=0;
    std::vector<TruePeak> tps; std::vector<std::vector<float>> delay; std::vector<float> tbuf,mbuf,maHist,gbuf;
    bool useLong=false; float kSL=0.f,kC=0.f,cSus=0.f; int susN=0; std::vector<float> dqV; std::vector<long long> dqI; int dqH=0, dqC=0; long long dqPos=0;
    // maximo deslizante de cap (la menor reduccion de los ultimos susN): solo la limitacion SOSTENIDA carga la etapa lenta
    float slideMax(float v){ if(susN<=0) return v; const int C=(int)dqV.size();
        while(dqC>0 && dqV[(size_t)((dqH+dqC-1)%C)] <= v) --dqC;
        dqV[(size_t)((dqH+dqC)%C)]=v; dqI[(size_t)((dqH+dqC)%C)]=dqPos; ++dqC;
        while(dqC>1 && dqI[(size_t)dqH] <= dqPos-susN){ dqH=(dqH+1)%C; --dqC; }
        ++dqPos; return dqV[(size_t)dqH]; }
    int holdFixN=0, hfC=0; float dzD=0.f; int holdN=0, holdC=0, sinceEv=0, sinceStart=0, gap1=0, gap2=0, minGap=48; float kAs=0.02f,kF=0.01f,kS=0.001f,wFast=0.5f,kAtk=0.f,gIn=1.f,ceil=1.f,rf=0,rs=0,slow=0,ma=1,envUp=0,upG=0,grLast=0;
};


// Cadena completa: ganancia + ascendente -> limitador A (estilo) -> limitador B (red de seguridad de pico real,
// 0,5 ms) para que la salida no pase nunca del techo, ni entre muestras. 1:1 y Delta se resuelven aqui.
// margen interno de la etapa B respecto al techo: asi el pico verdadero (medido con interpolacion 16x) tampoco lo pasa, ni con oversampling 4x
static constexpr float kSafetyMarginDb = 0.05f;
class Chain {
public:
    void prepare(double sr,int ch){ fs=sr; nch=ch; b.maxLookMs=1.0f; set(p); a.prepare(sr,ch); b.prepare(sr,ch); reset(); }
    void set(const Params& np){
        p=np; Params pa=np; pa.gainDb=0; pa.upward=0; pa.unity=false; pa.delta=false;
        Params pb=pa; pb.style=Aggressive; pb.lookMs=1.0f; pb.osFactor=16; pb.truePeak=np.truePeak; pb.attackMs=0; pb.autoRelease=true;
        pb.cw=1.f; pb.ctf=8.f; pb.cts=8.f; pb.cas=1.f; pb.ceilingDb=np.ceilingDb-kSafetyMarginDb;
        a.setParams(pa); b.setParams(pb);
        gIn=std::pow(10.f,np.gainDb/20.f);
        lat=a.latency()+b.latency();
        if((int)dl.size()!=nch||(int)dl[0].size()!=lat+1) dl.assign((size_t)nch,std::vector<float>((size_t)lat+1,0.f));
        up.setUp(np.upward,fs);
    }
    float* trace=nullptr;   // opcional: reduccion de ganancia (dB) de cada muestra del bloque (para la pantalla)
    int latency() const{ return lat; }
    float grDb() const{ return a.lastGainReductionDb()+b.lastGainReductionDb(); }
    // maxima reduccion (dB) de cualquier muestra desde la ultima llamada: el visor GR no se pierde los picos cortos que se oyen en Delta
    float takeGrPeakDb(){ const float v=grPk; grPk=0.f; return v; }
    void reset(){ a.reset(); b.reset(); for(auto&d:dl) std::fill(d.begin(),d.end(),0.f); wp=0; up.reset(); }
    void process(float** x,int n){
        for(int i=0;i<n;++i){
            float pk=0; for(int c=0;c<nch;++c) pk=std::max(pk,std::abs(x[c][i]*gIn));
            float u=up.gain(pk);
            float s[2]; for(int c=0;c<nch;++c){ s[c]=x[c][i]*gIn*u; dl[(size_t)c][(size_t)wp]=s[c]; }
            wp=(wp+1)%(int)dl[0].size();
            float* ptr[2]={&s[0],&s[1]};
            a.process(ptr,1); b.process(ptr,1);
            grPk=std::max(grPk,a.lastGainReductionDb()+b.lastGainReductionDb()); if(trace) trace[i]=a.lastGainReductionDb()+b.lastGainReductionDb();
            for(int c=0;c<nch;++c){
                float dry=dl[(size_t)c][(size_t)wp];   // senal retrasada lat muestras
                float y=s[c];
                if(p.delta) y=dry-y; else if(p.unity) y=y/gIn;
                x[c][i]=y;
            }
        }
    }
private:
    // Upward medido sobre el comportamiento de referencia: G = U - softmin(U, R(P)), P = nivel de pico (dB)
    struct Up{ float U=0,d=-120.f; float ka=0.01f,kr=0.0005f; double fs=48000;
        void setUp(float u,double f){U=u;fs=f; ka=1.f-std::exp(-1.f/(0.0026f*(float)f)); kr=1.f-std::exp(-1.f/(0.9f*(float)f));}
        void reset(){d=-120.f;}
        static float R(float p){ static const float t[19]={0.f,0.f,0.010f,0.020f,0.071f,0.207f,0.536f,1.110f,1.898f,2.845f,3.866f,4.981f,6.255f,7.741f,9.624f,11.834f,12.679f,13.179f,13.679f};
            float x=p+16.f; if(x<=0.f) return 0.f; if(x>=18.f) return t[18]+(x-18.f)*0.5f; int i=(int)x; float f=x-(float)i; return t[i]+(t[i+1]-t[i])*f; }
        float gain(float pk){ if(U<=0.01f) return 1.f; float L=20.f*std::log10(std::max(pk,1e-6f));
            d+=(L-d)*(L>d?ka:kr);
            float r=std::max(R(d),1e-6f), u=U; const float m=3.7f;
            float G=u-std::pow(std::pow(u,-m)+std::pow(r,-m),-1.f/m);
            return std::pow(10.f,G/20.f);} } up;
    float grPk=0.f; Params p; Limiter a,b; double fs=48000; int nch=2,lat=0,wp=0; float gIn=1.f; std::vector<std::vector<float>> dl;
};

} // namespace titmax
