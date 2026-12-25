#include "Bank.h"
#include <algorithm>
#include <cmath>
#include <vector>
namespace sdn {
using namespace std;
constexpr double pi=3.141592653589793, bands[]={63,125,250,500,1000,2000,4000,8000};

Point junction(Point size,int i) {
    Point a{};
    for(int k=0;k<3;++k) a[k]=size[k]*.5;
    int axis=(i%6)/2;
    a[axis]=size[axis]*(i%2);
    if(i>=6) {
        a[axis==0?1:0]*=.5;
        a[axis==2?1:2]*=1.5;
    }
    return a;
}
static double distance3(Point a,Point b) {
    return hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]);
}

void geometry(Room& r,const Spec& p,double fs) {
    Point pos[3]{};
    for(int i=0;i<3;i++) for(int k=0;k<3;k++)
        pos[i][k]=p.position[i][k]*p.size[k];
    if(r.inputs==1) for(int k=0;k<3;k++) pos[0][k]=(pos[0][k]+pos[1][k])*.5;
    double ref=cbrt(p.size[0]*p.size[1]*p.size[2])*.5/sqrt(r.count);
    double angle=p.angle*pi/180;
    for(int c=0;c<r.inputs+r.outputs;c++) {
        int m=c-r.inputs;
        bool receiver=m>=0;
        Point origin=pos[receiver?2:c];
        double surround[]={0,0,0,0,-150,150,-90,90};
        double theta=angle-(m<2?0:r.outputs==6?(m==4?-110:m==5?110:0):surround[m])*pi/180;
        Point dir={-sin(theta),cos(theta),0};
        if(receiver) for(int k=0;k<2;k++) {
            double axis=k==0?cos(angle):sin(angle);
            origin[k]=clamp(origin[k]+p.width*.5*(m<2?(2*m-1)*axis:dir[k]),.01,p.size[k]-.01);
        }
        if(receiver) origin[2]=clamp(origin[2],.01,p.size[2]-.01);
        auto path=[&](Point dest,double scale) {
            double d=distance3(origin,dest), gain=scale/max(1.,d);
            if(receiver && p.cardioid) {
                double dot=0;
                for(int k=0;k<3;k++) dot+=(dest[k]-origin[k])*dir[k];
                gain*=.5*(1+clamp(dot/max(d,1e-9),-1.,1.));
            }
            return Path{float(max(2.,d*fs/343)),float(m==3?0:gain)};
        };
        Path* paths=receiver?r.receive[m]:r.send[c];
        double sum=0;
        for(int i=0;i<r.count;i++) {
            paths[i]=path(junction(p.size,i),ref);
            sum+=paths[i].gain*paths[i].gain;
        }
        for(int i=0;i<r.count;i++)
            paths[i].gain=float(paths[i].gain/max(1.,sqrt(sum))*(receiver?.25:1/sqrt(r.inputs)));
        if(receiver) for(int k=0;k<r.inputs;k++) r.dry[m][k]=path(pos[k],1);
    }
}

// Fit the seven fixed-pole shelves in log magnitude, as in absorption_filters.py.
struct Grid {
    using Row=array<double,7>;
    double fs,k[7],den[7],air[8],q[8];
    Row weights[8];
    vector<Row> limit;
    Row row(double f) const {
        Row w{};
        for(int i=0;i<7;i++) {
            double v=tan(pi*f/fs)/k[i];
            v*=v; v*=v;
            w[i]=v/(1+v);
        }
        return w;
    }
    Grid(double rate,Room& r):fs(rate) {
        double h=50*pow(10.,-6.8346*pow(273.16/293.15,1.261)+4.6151);
        double oxygen=24+40400*h*(.02+h)/(.391+h), nitrogen=9+280*h;
        for(int i=0;i<7;i++) {
            k[i]=tan(pi*min(sqrt(bands[i]*bands[i+1]),fs*.45)/fs);
            double a=k[i]*k[i],b=sqrt(2.)*k[i];
            den[i]=1+b+a;
            r.poles[i][0]=2*(a-1)/den[i];
            r.poles[i][1]=(1-b+a)/den[i];
        }
        for(int i=0;i<8;i++) {
            double f=bands[i],fc=min(f,fs*.47);
            weights[i]=row(fc);
            q[i]=pow(sin(pi*fc/fs),2);
            air[i]=8.686*f*f*(1.84e-11+.01275*exp(-2239.1/293.15)/(oxygen+f*f/oxygen)
                                 +.1068*exp(-3352./293.15)/(nitrogen+f*f/nitrogen));
            limit.push_back(weights[i]);
            if(i<7) limit.push_back(row(min(sqrt(f*bands[i+1]),fs*.45)));
        }
        for(int i=0;i<=4096;i++) limit.push_back(row(fs*.499999*i/4096));
        for(int i=0;i<2048;i++) limit.push_back(row(pow(fs*.499999,i/2047.)));
    }
    void fit(Edge& e,const Spec& p,double distance) const {
        double target[8],u[8],loss[8]{};
        for(int i=0;i<128;i++) {
            double phase=(i+.5)*2*pi/128;
            double d=e.delay+p.spin*sin(phase)+p.wander*sin(phase*37);
            double f=d-floor(d);
            for(int j=0;j<8;j++) loss[j]+=log(max(1e-6,1-4*f*(1-f)*q[j]))/256;
        }
        for(int j=0;j<8;j++) {
            double v=log(10.)*(-3*e.delay/(fs*p.rt*p.scale[j])-distance*air[j]/20)
                    +.5*log(1-p.absorption[e.from%6][j])-loss[j];
            target[j]=clamp(v,log(1e-8),log(.995));
            u[j]=target[j]-(j?target[j-1]:0);
        }
        for(int iter=0;iter<7;iter++) {
            double mat[8][9]{};
            for(int j=0;j<8;j++) {
                double jac[8]={1},pred=u[0];
                for(int i=1;i<8;i++) {
                    double w=weights[j][i-1],v=exp(u[i]),a=1+w*(v-1);
                    pred+=log(a);
                    jac[i]=w*v/a;
                }
                for(int i=0;i<8;i++) {
                    for(int t=0;t<8;t++) mat[i][t]+=jac[i]*jac[t];
                    mat[i][8]+=jac[i]*(target[j]-pred);
                }
            }
            for(int i=0;i<8;i++) mat[i][i]+=1e-5;
            for(int i=0;i<8;i++) {
                double pivot=mat[i][i];
                for(int j=i;j<9;j++) mat[i][j]/=pivot;
                for(int t=0;t<8;t++) if(t!=i) {
                    double v=mat[t][i];
                    for(int j=i;j<9;j++) mat[t][j]-=v*mat[i][j];
                }
            }
            for(int i=0;i<8;i++) u[i]=clamp(u[i]+clamp(mat[i][8],-1.,1.),-12.,8.);
        }
        Row ratios{};
        for(int i=0;i<7;i++) {
            ratios[i]=exp(u[i+1])-1;
            double h=exp(.5*u[i+1]),cross=sqrt(2*h)*k[i],low=k[i]*k[i];
            e.b[i][0]=(h+cross+low)/den[i];
            e.b[i][1]=2*(low-h)/den[i];
            e.b[i][2]=(h-cross+low)/den[i];
        }
        double peak=0;
        for(auto& w:limit) {
            double v=1;
            for(int i=0;i<7;i++) v*=1+w[i]*ratios[i];
            peak=max(peak,v);
        }
        e.b[7][0]=min(exp(u[0]),.997/peak);
    }
};

Room design(const Spec& p,double fs,int inputs,int outputs) {
    Room r{};
    r.inputs=inputs; r.outputs=outputs; r.count=p.count;
    r.degree=min(p.count-1,p.quality==0?5:p.quality==1?7:p.count-1);
    r.period=64>>p.quality;
    r.spin=p.spin; r.wander=p.wander; r.stages=p.stages; r.diffusion=p.diffusion;
    r.wet=p.wet; r.output=p.output; r.early=p.early; r.late=p.late; r.direct=p.direct;
    for(int c=0;c<8;c++) for(int i=0;i<p.stages;i++)
        r.lengths[c][i]=max(1,int(nearbyint(fs*p.ms[i]*.001*(1+.037*c+.009*c*i))));
    geometry(r,p,fs);
    Grid grid(fs,r);
    int index[12][12]{},num=0;
    for(int i=0;i<p.count;i++) for(int j=0;j<p.count;j++) {
        int d=abs(i-j);
        if(!d || (min(d,p.count-d)>r.degree/2 && d!=p.count/2)) continue;
        Edge& e=r.edges[num];
        index[i][j]=num++;
        e.from=i; e.to=j;
        double dist=distance3(junction(p.size,i),junction(p.size,j));
        e.delay=float(max(3.,dist*fs/343));
        e.modulation=p.spin*sin(j*2.1+i)+p.wander*sin(i*1.7);
        grid.fit(e,p,dist);
    }
    for(int i=0;i<num;i++) {
        auto& e=r.edges[i];
        e.reverse=index[e.to][e.from];
    }
    return r;
}
}
