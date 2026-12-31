#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <vector>
#include <random>
#include <functional>
#include <filesystem>
#include <numeric>
#include <string>
using namespace std;
namespace fs=std::filesystem;
constexpr double pi=3.141592653589793, rad=pi/180, eps=1e-7;
struct V {
    double x=0,y=0,z=0;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(double k)const{return {x*k,y*k,z*k};}
    V operator/(double k)const{return *this*(1/k);}
    V& operator+=(V b){return *this=*this+b;}
    double norm2()const{return x*x+y*y+z*z;}
    double len()const{return sqrt(norm2());}
    V unit()const{return *this/len();}
};
V X{1,0,0},Y{0,1,0},Z{0,0,1};
double dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
ostream& operator<<(ostream& o,V v){return o<<v.x<<" "<<v.y<<" "<<v.z;}
istream& operator>>(istream& i,V& v){return i>>v.x>>v.y>>v.z;}
void check(bool ok,string msg){if(!ok)throw runtime_error(msg);}
V dir(double a){return {cos(a*rad),sin(a*rad),0};}
double peak(V v){return max({v.x,v.y,v.z});}
V cie[781];
void colorTable(){
    ifstream f("CIE_xyz_1931_2deg.csv");
    for(int i=360;i<=780;i++){
        char c;int n; auto& v=cie[i];
        check(bool(f>>n>>c>>v.x>>c>>v.y>>c>>v.z)&&n==i,"Missing or invalid CIE table");
    }
}
V linearRGB(V t){
    return {3.2404542*t.x-1.5371385*t.y-.4985314*t.z,
           -.969266*t.x+1.8760108*t.y+.041556*t.z,
            .0556434*t.x-.2040259*t.y+1.0572252*t.z};
}
V XYZ(V t){
    return {.4124564*t.x+.3575761*t.y+.1804375*t.z,
            .2126729*t.x+.7151522*t.y+.072175*t.z,
            .0193339*t.x+.119192*t.y+.9503041*t.z};
}
double encode(double v){return v<=.0031308?12.92*v:1.055*pow(v,1/2.4)-.055;}
double decode(double v){return v<=.04045?v/12.92:pow((v+.055)/1.055,2.4);}
struct Glass{double n,mu;};
// SCHOTT Sellmeier coefficients (micrometres). Interpolate optical depth per mm.
Glass glass(int m,int nm){
    if(m==0)return {1,0};
    double u=nm*nm*1e-6;
    double n2=m==1?1+1.03961212*u/(u-.00600069867)+.231792344*u/(u-.0200179144)+1.01046945*u/(u-103.560653):
                    1+1.73759695*u/(u-.013188707)+.313747346*u/(u-.0623068142)+1.89878101*u/(u-155.23629);
    static const double wl[]={380,390,400,405,420,436,460,500,546,580,620,660,700,1060};
    static const double tau[][14]={
        {.983,.989,.992,.993,.993,.992,.993,.994,.996,.995,.994,.994,.996,.997},
        {.120,.390,.600,.670,.810,.870,.920,.953,.978,.984,.981,.981,.985,.998}};
    int i=1; while(nm>wl[i])++i;
    double t=(nm-wl[i-1])/(wl[i]-wl[i-1]);auto p=tau[m-1];
    return {sqrt(n2),-((1-t)*log(p[i-1])+t*log(p[i]))/25};
}
enum Kind {Tri,Hex,Box,Right,Mirror};
const char* names[]={"triangle","hexagon","block","right","mirror"};
struct Face {V n;double h;};
struct Optic {
    Kind kind=Tri; int mat=1;
    V center{},size{30,30,28},angles{}; // Z yaw, Y pitch, X roll, degrees
    double rho=.94;
    vector<Face> faces; vector<V> rim;
    V thick,lo,hi;
    void prepare(){
        V a=dir(angles.x),b=cross(Z,a);
        V e=a*cos(angles.y*rad)-Z*sin(angles.y*rad),g=cross(e,b);
        V f=b*cos(angles.z*rad)+g*sin(angles.z*rad),k=cross(e,f);
        thick=k*(size.z*.5);
        rim.clear();faces.clear();
        double w=size.x*.5,h=size.y*.5;
        if(kind==Tri)rim={e*(-w)-f*h,e*w-f*h,f*h};
        else if(kind==Right)rim={e*(-w)-f*h,e*w-f*h,e*(-w)+f*h};
        else if(kind==Hex)for(int i=0;i<6;++i)rim.push_back(e*(w*cos(i*pi/3))+f*(h*sin(i*pi/3)));
        else rim={e*(-w)-f*h,e*w-f*h,e*w+f*h,e*(-w)+f*h};
        for(auto& q:rim)q+=center;
        for(size_t i=0;i<rim.size();i++){
            V n=cross(rim[(i+1)%rim.size()]-rim[i],k).unit();
            faces.push_back({n,dot(n,rim[i]-center)});
        }
        faces.push_back({k,size.z*.5});faces.push_back({k*(-1),size.z*.5});
        lo=hi=rim[0];
        for(auto q:rim)for(int s:{-1,1}){
            V p=q+thick*s;
            lo={min(lo.x,p.x),min(lo.y,p.y),min(lo.z,p.z)};
            hi={max(hi.x,p.x),max(hi.y,p.y),max(hi.z,p.z)};
        }
    }
    bool intersect(V p,V d,bool inside,double& nearest,V& normal)const{
        V q=p-center;
        double enter=-1e20,leave=1e20;V in,out;
        for(auto plane:faces){
            double a=dot(plane.n,d),b=plane.h-dot(plane.n,q);
            if(abs(a)<1e-13){if(b< -eps)return false;continue;}
            double t=b/a;
            if(a<0){if(t>enter){enter=t;in=plane.n;}}
            else if(t<leave){leave=t;out=plane.n;}
            if(enter>leave)return false;
        }
        double t=inside?leave:enter;
        if(t<=eps||t>=nearest)return false;
        normal=inside?out*(-1):in;nearest=t;return true;
    }
};
struct Lamp{
    V p{},angles{}; double width=5,height=5,fan=0,spread=0; // full angular widths
    int nm=0;double watts=.01;
};
struct Scene{
    int mode=3; double width=600,height=450,air=0,exposure=1;
    vector<Optic> parts;vector<Lamp> lamps;
    // Split the longest center extent. Escape indices skip whole subtrees on a miss.
    struct Node{V lo,hi;int part=-1,after=0;};
    vector<Node> tree;
    void build(vector<int>& indices,int first,int end){
        auto& o=parts[indices[first]];
        Node box{o.lo,o.hi};
        V low=o.center,high=low;
        auto grow=[](V& a,V& b,V p){
            a={min(a.x,p.x),min(a.y,p.y),min(a.z,p.z)};
            b={max(b.x,p.x),max(b.y,p.y),max(b.z,p.z)};
        };
        for(int j=first+1;j<end;j++){
            auto& p=parts[indices[j]];grow(box.lo,box.hi,p.lo);grow(box.lo,box.hi,p.hi);grow(low,high,p.center);
        }
        size_t at=tree.size();tree.push_back(box);
        if(end-first==1)tree[at].part=indices[first];
        else{
            V span=high-low,axis=span.x==peak(span)?X:span.y==peak(span)?Y:Z;
            int mid=(first+end)/2;
            nth_element(indices.begin()+first,indices.begin()+mid,indices.begin()+end,[&](int a,int b){
                return dot(parts[a].center,axis)<dot(parts[b].center,axis);
            });
            build(indices,first,mid);build(indices,mid,end);
        }
        tree[at].after=int(tree.size());
    }
    void prepare(){
        for(auto& o:parts)o.prepare();
        tree.clear();
        if(parts.size()>8){
            vector<int> ids(parts.size());iota(ids.begin(),ids.end(),0);
            tree.reserve(2*parts.size());build(ids,0,int(ids.size()));
        }
    }
    int traceOutside(V p,V d,double& dist,V& n)const{
        int hit=-1;
        if(tree.empty()){
            for(int j=0;j<int(parts.size());j++)if(parts[j].intersect(p,d,false,dist,n))hit=j;
            return hit;
        }
        auto inv=[](double a){return abs(a)<1e-25?copysign(1e25,a):1/a;};
        V id{inv(d.x),inv(d.y),inv(d.z)};
        for(int i=0;i<int(tree.size());){
            auto& q=tree[i];
            double a=0,b=dist;
            auto slab=[&](double low,double high,double origin,double k){
                double t0=(low-origin-eps)*k,t1=(high-origin+eps)*k;
                a=max(a,min(t0,t1));b=min(b,max(t0,t1));return a<=b;
            };
            if(!slab(q.lo.x,q.hi.x,p.x,id.x)||!slab(q.lo.y,q.hi.y,p.y,id.y)||!slab(q.lo.z,q.hi.z,p.z,id.z)){
                i=q.after;continue;
            }
            if(q.part>=0&&parts[q.part].intersect(p,d,false,dist,n))hit=q.part;
            ++i;
        }
        return hit;
    }
};
struct BeamFrame {
    V d,u,v;
    BeamFrame(const Lamp& l,int mode){
        V a=dir(l.angles.x),b=cross(Z,a);
        double pitch=mode==2?0:l.angles.y*rad,roll=mode==2?0:l.angles.z*rad;
        d=a*cos(pitch)-Z*sin(pitch);u=b*cos(roll)+cross(d,b)*sin(roll);v=cross(d,u);
    }
};
// Separating axes of two convex polyhedra. A source is a zero-thickness rectangle.
struct Hull {
    vector<V> points,normals,edges;
    explicit Hull(const Optic& o){
        for(auto f:o.faces)normals.push_back(f.n);
        edges.push_back(o.thick.unit());
        for(size_t i=0;i<o.rim.size();i++){
            V a=o.rim[i];points.push_back(a-o.thick);points.push_back(a+o.thick);
            edges.push_back((o.rim[(i+1)%o.rim.size()]-a).unit());
        }
    }
    Hull(const Lamp& l,int mode){
        BeamFrame b(l,mode);edges={b.u,b.v};normals={b.d,b.u,b.v};
        for(int i:{1,-1})for(int j:{1,-1})
            points.push_back(l.p+b.u*(i*l.width*.5)+b.v*(mode==2?0:j*l.height*.5));
    }
    bool intersects(const Hull& other)const{
        auto separates=[&](V n){
            double len=n.len();if(len<1e-10)return false;
            double a=1e100,b=-1e100,c=1e100,d=-1e100;
            for(V p:points){double h=dot(p,n);a=min(a,h);b=max(b,h);}
            for(V p:other.points){double h=dot(p,n);c=min(c,h);d=max(d,h);}
            return max(a-d,c-b)>eps*len;
        };
        for(V n:normals)if(separates(n))return false;
        for(V n:other.normals)if(separates(n))return false;
        for(V a:edges)for(V b:other.edges)if(separates(cross(a,b)))return false;
        return true;
    }
};
// The ray state has one containing medium. All dielectrics must be air spaced.
void validateScene(const Scene& s){
    check(!s.lamps.empty(),"Scene needs a lamp");
    const double z=s.lamps[0].p.z;
    vector<Hull> hulls;
    for(const auto& o:s.parts){
        if(s.mode==2)check(abs(o.angles.y)+abs(o.angles.z)<eps&&z>o.lo.z+eps&&z<o.hi.z-eps,
                        "Use upright 2D optics spanning the lamp plane.");
        else check(o.lo.z>eps,"Raise the optic above the detector.");
        Hull h(o);
        for(auto& b:hulls)check(!h.intersects(b),"Leave an air gap between optics.");
        hulls.push_back(move(h));
    }
    for(auto& l:s.lamps){
        check(l.fan>=0&&l.fan<180&&l.spread>=0&&l.spread<180,"Beam angles must be in [0,180).");
        if(s.mode==2)check(abs(l.p.z-z)<eps,"Place 2D lamps in a common horizontal plane.");
        Hull h(l,s.mode);
        if(s.mode==3)for(auto p:h.points)check(p.z>eps,"Raise the lamp aperture above the detector.");
        for(auto& b:hulls)check(!h.intersects(b),"Keep lamp apertures clear of optics.");
    }
}
void save(const Scene& s,fs::path path){
    validateScene(s);
    ofstream o(path); o<<setprecision(17)<<"bench "<<s.mode<<" "<<s.width<<" "<<s.height<<" "<<s.air<<" "<<s.exposure<<"\n";
    for(auto& p:s.parts)o<<names[p.kind]<<" "<<p.mat<<" "<<p.center<<" "<<p.size<<" "<<p.angles<<" "<<p.rho<<"\n";
    for(auto& l:s.lamps)o<<"lamp "<<l.p<<" "<<l.angles<<" "<<l.width<<" "<<l.height<<" "<<l.fan<<" "<<l.spread<<" "<<l.nm<<" "<<l.watts<<"\n";
    check(bool(o),"Cannot write scene");
}
Scene load(fs::path path){
    ifstream f(path);Scene s; string line;int row=0;
    while(getline(f,line)){
        ++row;istringstream i(line);string key;if(!(i>>key)||key[0]=='#')continue;
        bool valid=true;
        if(key=="bench"){
            i>>s.mode>>s.width>>s.height>>s.air>>s.exposure;
            valid=(s.mode==2||s.mode==3)&&s.width>0&&s.height>0&&s.air>=0&&s.exposure>0;
        }else if(key=="lamp"){
            Lamp l;i>>l.p>>l.angles>>l.width>>l.height>>l.fan>>l.spread>>l.nm>>l.watts;
            valid=(l.nm==0||(l.nm>=380&&l.nm<=780))&&l.width>=0&&l.height>=0&&l.watts>=0;
            s.lamps.push_back(l);
        }else{
            Optic o;int j=0;while(j<5&&key!=names[j])j++;
            i>>o.mat>>o.center>>o.size>>o.angles>>o.rho;
            valid=j<5&&o.mat>=1&&o.mat<=2&&o.rho>=0&&o.rho<=1&&min({o.size.x,o.size.y,o.size.z})>0;
            o.kind=Kind(j);s.parts.push_back(o);
        }
        check(valid&&bool(i),"Invalid scene line "+to_string(row));
    }
    check(!s.lamps.empty(),"Scene needs a lamp");
    s.prepare();validateScene(s);return s;
}
// Stokes coordinates in the transverse frame (axis, direction cross axis).
struct Polar{
    double i=1,q=0,u=0,v=0;
    Polar rotate(double a,double b)const{
        return {i,(a*a-b*b)*q+2*a*b*u,(a*a-b*b)*u-2*a*b*q,v};
    }
    Polar atten(double t)const{return {i*t,q*t,u*t,v*t};}
    Polar split(complex<double> a,complex<double> b)const{
        double l=.5*norm(a)*(i+q),r=.5*norm(b)*(i-q);
        auto c=a*conj(b)*complex<double>(u,v);
        return {l+r,l-r,c.real(),c.imag()};
    }
};
struct Ray{V p,d,axis; Polar power;int medium=-1;};
struct Boundary{Ray r,t;};
Boundary bend(Ray a,V n,double eta,int to){
    double ci=clamp(-dot(n,a.d),0.,1.),ct2=1-eta*eta*(1-ci*ci);
    V s=cross(a.d,n); s=s.len()<1e-10?a.axis:s.unit();
    Polar pol=a.power.rotate(dot(a.axis,s),dot(cross(a.d,a.axis),s));
    Boundary b;
    b.r={a.p,a.d+n*(2*ci),s,{},a.medium};
    b.t.power={0};
    if(ct2>0){
        double ct=sqrt(ct2),rs=(eta*ci-ct)/(eta*ci+ct),rp=(ci-eta*ct)/(ci+eta*ct);
        b.r.power=pol.split(rs,rp);
        b.t={a.p,(a.d*eta+n*(eta*ci-ct)).unit(),s,
             pol.split(sqrt(max(0.,1-rs*rs)),sqrt(max(0.,1-rp*rp))),to};
    }else{
        // Both TIR reflectances are one. Retain the differential phase in U,V.
        b.r.power=pol;
        if(pol.u!=0||pol.v!=0){
            complex<double> ct(0,sqrt(-ct2));
            b.r.power=pol.split((eta*ci-ct)/(eta*ci+ct),(ci-eta*ct)/(ci+eta*ct));
        }
    }
    return b;
}
struct Energy {
    double input=0,detected=0,lost=0,escaped=0,cut=0;
    double error()const{return input-detected-lost-escaped-cut;}
};
struct Grid{
    int w,h;vector<V> a;vector<double> flux;
    Grid(int x,int y):w(x),h(y),a(x*y),flux(x*y){}
    int pixel(double x,double y)const{
        return (x>=0&&x<1&&y>=0&&y<1)?int(x*w)+w*int(y*h):-1;
    }
};
using Lines=function<void(V,V,V,double)>;
// Ray power already integrates the source aperture and angular cell. No additional 1/r^2.
struct Engine {
    const Scene& s;
    Grid& g;
    Lines draw;
    Energy E{};
    double cutoff=1e-6;int maxDepth=32;
    Glass med[3]; int nm=0;
    void ray(Ray a,double threshold,int depth){
        if(a.power.i<=threshold||depth>=maxDepth){E.cut+=a.power.i;return;}
        int id=a.medium,hit=-1;V n;
        bool floor=s.mode==3&&a.d.z< -1e-12;
        double dist=floor?-a.p.z/a.d.z:1e18;
        if(dist<=eps){E.escaped+=a.power.i;return;}
        if(id>=0){
            if(s.parts[id].intersect(a.p,a.d,true,dist,n))hit=id;
        }else hit=s.traceOutside(a.p,a.d,dist,n);
        Glass from=med[id<0?0:s.parts[id].mat];
        if(draw){
            double len=min(dist,3*(s.width+s.height));
            draw(a.p,a.p+a.d*len,cie[nm]*a.power.i,from.mu);
        }
        if(hit<0&&!floor){E.escaped+=a.power.i;return;}
        double k=exp(-from.mu*dist);
        E.lost+=a.power.i*(1-k);a.power=a.power.atten(k);
        a.p+=a.d*dist;
        if(hit<0){
            int j=g.pixel(.5+a.p.x/s.width,.5+a.p.y/s.height);
            if(j>=0){
                g.flux[j]+=a.power.i;g.a[j]+=cie[nm]*a.power.i;E.detected+=a.power.i;
            }else E.escaped+=a.power.i;
            return;
        }
        auto& o=s.parts[hit];
        if(o.kind==Mirror){
            E.lost+=a.power.i*(1-o.rho);
            a.power=a.power.atten(o.rho);
            a.d=a.d-n*(2*dot(a.d,n));a.axis=a.axis-n*(2*dot(a.axis,n));
            a.power.u*=-1;a.power.v*=-1;
            ray(a,threshold,depth+1);return;
        }
        int to=id<0?hit:-1;
        auto b=bend(a,n,from.n/med[to<0?0:o.mat].n,to);
        ray(b.r,threshold,depth+1);
        if(b.t.power.i>0)ray(b.t,threshold,depth+1);
    }
    void lamp(const Lamp& l,int count,int step=5,int nx=0,int ny=0,int seed=0){
        if(!l.watts)return;
        BeamFrame frame(l,s.mode);V d=frame.d,u=frame.u,v=frame.v;
        if(nx)count=nx*ny;
        mt19937 rnd(391+seed);uniform_real_distribution<double> rand01(0,1);
        E.input+=l.watts;
        // Shift a low-discrepancy sequence per wavelength and worker. Collimated
        // inverse problems instead use the explicit nx by ny aperture lattice.
        auto wrap=[](double a){return a-floor(a);};
        auto radical=[](int j,int base){
            double z=0,k=1./base;
            while(j){z+=(j%base)*k;k/=base;j/=base;}
            return z;
        };
        for(nm=l.nm?l.nm:380;nm<=(l.nm?l.nm:780);nm+=step){
            med[0]={1,s.air}; med[1]=glass(1,nm);med[2]=glass(2,nm);
            double w=l.watts/count*(l.nm?1.:step/400.*((nm==380||nm==780)?.5:1));
            double dx=rand01(rnd),dy=rand01(rnd),da=rand01(rnd),de=rand01(rnd);
            for(int j=0;j<count;j++){
                double x=nx?(j%nx+.5)/nx:wrap(dx+j/double(count));
                double y=nx?(j/nx+.5)/ny:wrap(dy+radical(j,2));
                V p=l.p+u*((x-.5)*l.width);
                if(s.mode==3)p+=v*((y-.5)*l.height);
                double az=l.fan?rad*l.fan*(wrap(da+radical(j,3))-.5):0;
                double el=s.mode==2||!l.spread?0:rad*l.spread*(wrap(de+radical(j,5))-.5);
                V r=(d*cos(az)+u*sin(az))*cos(el)+v*sin(el);
                ray({p,r,cross(v,r).unit(),{w}},cutoff*w,0);
            }
        }
    }
};
