#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <commdlg.h>
#include <shellapi.h>
#include <future>
#include <thread>
#include <chrono>
#include "inverse.hpp"
using namespace Gdiplus;
using Path=fs::path;
Path uniqueFolder(Path parent,const wstring& stem){
    fs::create_directories(parent);
    for(int i=1;;i++){
        Path d=parent/(stem+L"-"+to_wstring(i));
        if(fs::create_directory(d))return d;
    }
}
unsigned pixel(V v,double gain){
    auto channel=[&](double c){return unsigned(255*encode(clamp(c*gain,0.,1.))+.5);};
    return 0xff000000u|(channel(v.x)<<16)|(channel(v.y)<<8)|channel(v.z);
}
vector<unsigned> rgb(const Grid& g,double scale){
    vector<unsigned> result;
    result.reserve(g.a.size());
    for(auto v:g.a)result.push_back(pixel(linearRGB(v),scale));
    return result;
}
void png(Path path,int w,int h,vector<unsigned> data){
    Bitmap b(w,h,w*4,PixelFormat32bppARGB,(BYTE*)data.data());
    const CLSID enc={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    check(b.Save(path.c_str(),&enc,nullptr)==Ok,"PNG export failed");
}
Grid readImage(Path path,int side){
    Bitmap bitmap(path.c_str());
    int w=bitmap.GetWidth(),h=bitmap.GetHeight();
    check(bitmap.GetLastStatus()==Ok&&w>0&&h>0,"Cannot decode image");
    double resize=min(1.,double(side)/max(w,h));
    Grid g(max(1,int(round(w*resize))),max(1,int(round(h*resize))));
    BitmapData data;Rect r(0,0,w,h);
    check(bitmap.LockBits(&r,ImageLockModeRead,PixelFormat32bppARGB,&data)==Ok,"Image pixel format unavailable");
    // Area average in linear light. Integer edge coordinates avoid half-pixel
    // biases on nonintegral scales and preserve alpha coverage over black.
    double lut[256];for(int i=0;i<256;i++)lut[i]=decode(i/255.);
    for(int y=0;y<h;y++){
        auto p=(unsigned*)((BYTE*)data.Scan0+ptrdiff_t(data.Stride)*y);
        long long top=1LL*y*g.h,bottom=top+g.h;
        for(int x=0;x<w;x++){
            unsigned c=p[x];long long left=1LL*x*g.w,right=left+g.w;
            V col=XYZ({lut[(c>>16)&255],lut[(c>>8)&255],lut[c&255]})*((c>>24)/255.);
            for(int v=int(top/h);1LL*v*h<bottom;v++)for(int u=int(left/w);1LL*u*w<right;u++){
                auto dx=min(right,1LL*(u+1)*w)-max(left,1LL*u*w);
                auto dy=min(bottom,1LL*(v+1)*h)-max(top,1LL*v*h);
                double weight=double(dx*dy);int j=v*g.w+u;
                g.a[j]+=col*weight;g.flux[j]+=weight;
            }
        }
    }
    bitmap.UnlockBits(&data);
    for(size_t i=0;i<g.a.size();i++)g.a[i]=g.a[i]/g.flux[i];
    fill(g.flux.begin(),g.flux.end(),0.);
    return g;
}
void orbit(Scene& s,double a){
    auto& l=s.lamps[0];
    l.p=dir(a)*286+Z*l.p.z;
    l.angles.x=remainder(a+180,360.);
}
Scene demo(int id){
    Scene s;
    auto add=[&](Kind kind,int mat,double x,double y,double z,double a,double w,double h){
        Optic p;p.kind=kind;p.mat=mat;p.center={x,y,z*.5+.5};p.angles={a,0,0};p.size={w,h,z};s.parts.push_back(p);
    };
    if(id==0){
        s.mode=2;s.height=400;
        add(Tri,2,-118,70,40,-34,86,43*sqrt(3.));
        add(Mirror,1,-66,-85,40,-18,142,3);
        s.lamps.push_back({{-270,70,19},{},5,2,0,0,0,.1});
    }else if(id==1){
        s.height=540;
        s.lamps.push_back({{0,0,23},{0,3.4,0},3,15,.42,4.7,0,.15});orbit(s,180);
        add(Tri,2,-131,0,34,-34,40,20*sqrt(3.));
        add(Hex,1,-58,-46,32,15,34,34);
        add(Box,1,28,18,29,24,27,27);
        add(Tri,1,118,-59,30,42,32,16*sqrt(3.));
        add(Tri,2,16,97,32,-73,43,21.5*sqrt(3.));
        for(int i=0;i<17;i++){
            double r=i%2?174:214;V p=dir(i*360./17+7)*r;
            add(i%3?Hex:Tri,i%2+1,p.x,p.y,32,37.*i,27,26);
        }
        add(Hex,2,91,82,34,15,28,28);
        add(Box,1,-80,87,27,51,21,21);
        add(Tri,2,-31,65,34,23,23,11.5*sqrt(3.));
        for(auto& p:s.parts)p.mat=2;
        s.parts[0].angles.x=89;s.parts[0].center=V{-88,0,17.5}-cross(Z,dir(89))*(10*sqrt(3.));
    }else{
        s.height=390;
        add(Tri,2,-105,85,65,-34,85,42.5*sqrt(3.));
        s.lamps.push_back({{-280,85,55},{0,8,0},6,21,0,4,0,.018});
        s.exposure=1.6;
    }
    s.prepare();return s;
}
struct Camera{
    double az=0,tilt=0,span=600,vert=450;
    V map(V p)const{
        V x=dir(az),y=cross(Z,x);
        return {.5+dot(p,x)/span,.5+(dot(p,y)*cos(tilt*rad)-p.z*sin(tilt*rad))/vert,0};
    }
};
void line(Grid& g,V a,V b,V c,double opticalDepth){
    a.x*=g.w;a.y*=g.h;b.x*=g.w;b.y*=g.h;
    V d=b-a;double t0=0,t1=1;
    auto clip=[&](double x,double dx,double hi){
        if(abs(dx)<1e-12)return x>=0&&x<hi;
        double u=-x/dx,v=(hi-x)/dx;
        t0=max(t0,min(u,v));t1=min(t1,max(u,v));return t1>t0;
    };
    if(!clip(a.x,d.x,g.w)||!clip(a.y,d.y,g.h))return;
    int n=max(1,int(ceil((t1-t0)*d.len()*1.3)));
    c=c*((t1-t0)*d.len()/n);
    double dt=(t1-t0)/n;
    V power=c*exp(-opticalDepth*(t0+dt*.5));
    double decay=exp(-opticalDepth*dt);
    for(int j=0;j<n;j++){
        double t=t0+(t1-t0)*(j+.5)/n;
        V p=a+d*t;
        int x=int(p.x),y=int(p.y);
        if(x>=0&&y>=0&&x<g.w&&y<g.h)g.a[y*g.w+x]+=power;
        power=power*decay;
    }
}
Grid blur(Grid g,int times){
    vector<V> a(g.a.size());
    for(int pass=0;pass<times;++pass){
        for(int d:{1,g.w}){
            for(int i=0;i<int(a.size());i++){
                int pos=d==1?i%g.w:i/g.w,last=(d==1?g.w:g.h)-1;
                a[i]=(g.a[pos?i-d:i]+g.a[i]*2+g.a[pos==last?i:i+d])*.25;
            }
            g.a.swap(a);
        }
    }
    return g;
}
Energy simulate(const Scene& s,Grid& g,int count,int step,Grid* paths=nullptr,Camera cam={},int density=0,int seed=0,double cutoff=1e-6){
    Engine tr{s,g,{}};
    tr.cutoff=cutoff;
    if(paths)tr.draw=[&](V a,V b,V v,double mu){line(*paths,cam.map(a),cam.map(b),v,mu*(b-a).len());};
    for(const auto& l:s.lamps){
        if(density)sampleLamp(tr,l,density);
        else{
            tr.lamp(l,count,step,0,0,seed);
            if(!l.nm)seed++;
        }
    }
    return tr.E;
}
// Independent aperture batches and per-worker accumulators. Sum in fixed order.
Energy parallelTrace(const Scene& scene,Grid& g,int count,int step,Grid* paths=nullptr,Camera cam={},double cutoff=1e-6){
    int threads=min(4,count/16);
    if(threads<2)return simulate(scene,g,count,step,paths,cam,0,0,cutoff);
    struct Batch{Grid field,paths;Energy e;};
    vector<future<Batch>> jobs;
    for(int i=0;i<threads;i++)jobs.push_back(async(launch::async,[&,i](){
        Batch b{Grid(g.w,g.h),Grid(paths?paths->w:0,paths?paths->h:0),{}};
        Scene s=scene;int n=count/threads+int(i<count%threads);
        for(auto& l:s.lamps)l.watts*=double(n)/count;
        b.e=simulate(s,b.field,n,step,paths?&b.paths:nullptr,cam,0,100003*i,cutoff);
        return b;
    }));
    Energy sum;
    for(auto& job:jobs){
        Batch b=job.get();
        for(size_t i=0;i<g.a.size();i++){g.a[i]+=b.field.a[i];g.flux[i]+=b.field.flux[i];}
        if(paths)for(size_t i=0;i<paths->a.size();i++)paths->a[i]+=b.paths.a[i];
        sum.input+=b.e.input;sum.escaped+=b.e.escaped;sum.detected+=b.e.detected;
        sum.lost+=b.e.lost;sum.cut+=b.e.cut;
    }
    return sum;
}
Energy verifyProjection(const Scene& s,Grid& g){
    if(s.lamps.size()<24)return simulate(s,g,1,5,nullptr,{},13);
    struct Partial{Grid field;Energy energy;};
    array<future<Partial>,4> batch;
    for(int i=0;i<4;i++)batch[i]=async(launch::async,[&,i]{
        Partial r{Grid(g.w,g.h),{}};Engine tr{s,r.field,{}};
        for(size_t j=i;j<s.lamps.size();j+=4)sampleLamp(tr,s.lamps[j],13);
        r.energy=tr.E;return r;
    });
    Energy sum;
    for(auto& job:batch){
        auto b=job.get();auto e=b.energy;
        for(size_t i=0;i<g.a.size();i++){g.a[i]+=b.field.a[i];g.flux[i]+=b.field.flux[i];}
        sum.input+=e.input;sum.escaped+=e.escaped;sum.detected+=e.detected;
        sum.lost+=e.lost;sum.cut+=e.cut;
    }
    return sum;
}
void stats(ostream& o,Energy e){
    o<<setprecision(12)<<"input_W "<<e.input<<"\ndetector_W "<<e.detected<<"\nabsorbed_W "<<e.lost
     <<"\nescaped_W "<<e.escaped<<"\ntruncated_W "<<e.cut<<"\nclosure_error_W "<<e.error()<<"\n";
}
void exportGrid(Path file,const Scene& s,const Grid& g){
    ofstream f(file);f<<"col,row,x_mm,y_mm,W_per_m2,lux,X_per_m2,Y_per_m2,Z_per_m2\n"<<setprecision(11);
    double k=1/area(s,g);
    for(int y=0;y<g.h;y++)for(int x=0;x<g.w;x++){
        int j=y*g.w+x;V v=g.a[j]*k;
        f<<x<<","<<y<<","<<((x+.5)/g.w-.5)*s.width<<","<<((y+.5)/g.h-.5)*s.height
         <<","<<g.flux[j]*k<<","<<683*v.y<<","<<v.x<<","<<v.y<<","<<v.z<<"\n";
    }
    check(bool(f),"Detector export failed");
}
void render(const Scene& s,Path out,int count=3000,int step=2,int side=800){
    fs::create_directories(out);save(s,out/"layout.scene");
    int w=max(1,int(side*s.width/max(s.width,s.height))),h=max(1,int(side*s.height/max(s.width,s.height)));
    Grid g(w,h),p(w,h);
    Energy e=parallelTrace(s,g,count,step);
    // Path diagram uses a separate, less dense aperture sample. It has no influence on flux.
    Grid scratch(1,1);
    parallelTrace(s,scratch,min(70,count),step,&p,{0,0,s.width,s.height},5e-5);
    ofstream o(out/"energy.txt");stats(o,e);
    o<<"aperture_samples_per_wavelength "<<count<<"\nspectral_step_nm "<<step<<"\n";
    check(bool(o),"Cannot write energy report");
    png(out/"paths.png",w,h,rgb(blur(p,1),s.exposure*950*800/w));
    if(s.mode==3){
        Grid display=blur(g,max(2,int(round(pow(w/220.,2)*1.3))));
        for(auto& v:display.a){
            v=v*(s.exposure/area(s,g));v=v/(1+max(0.,peak(linearRGB(v))));
        }
        png(out/"table.png",w,h,rgb(display,1));
        png(out/"raw.png",w,h,rgb(g,s.exposure/area(s,g)));
        exportGrid(out/"detector.csv",s,g);
    }
}
#include "report.hpp"
double writeDesign(const Fit& fit,const Grid& target,Path out,const char* mode){
    fs::create_directories(out);
    save(fit.scene,out/"layout.scene");
    Scene s=load(out/"layout.scene");
    Grid g(target.w,target.h);
    auto e=verifyProjection(s,g);
    double k=1/area(s,g),err=difference(target,g,k);
    png(out/"target.png",g.w,g.h,rgb(target,1));
    png(out/"prediction.png",g.w,g.h,rgb(g,k));
    vector<unsigned> diff;
    for(size_t j=0;j<g.a.size();j++){
        V d=linearRGB(target.a[j]-g.a[j]*k);
        diff.push_back(pixel({abs(d.x),abs(d.y),abs(d.z)},1));
    }
    png(out/"error.png",g.w,g.h,diff);
    exportGrid(out/"detector.csv",s,g);
    ofstream o(out/"report.txt");
    o<<"mode "<<mode<<"\nresolution "<<g.w<<" "<<g.h<<"\noptics "<<s.parts.size()
     <<"\nactive_spectral_channels "<<count_if(s.lamps.begin(),s.lamps.end(),[](Lamp l){return l.watts>0;})
     <<"\nrelative_XYZ_L2_first_sweep "<<fit.initial<<"\nrelative_XYZ_L2_fit "<<fit.error
     <<"\nrelative_XYZ_L2_retrace "<<err<<"\n";stats(o,e);
    check(bool(o),"Could not write design report");
    designReport(s,out,g.w,g.h,mode,fit.error,err,e);
    return err;
}
double design(const Grid& target,Path out,int limit,bool lines,int material){
    return writeDesign(solve(target,limit,lines,material),target,out,lines?"strokes":"panels");
}

#include "steer.hpp"
#include "checks.hpp"
#include "desktop.hpp"

int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int){
    int argc;LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    auto base=fs::current_path();
    wchar_t exe[32768];GetModuleFileNameW(nullptr,exe,32768);
    fs::current_path(Path(exe).parent_path());
    ULONG_PTR token;GdiplusStartupInput init;GdiplusStartup(&token,&init,nullptr);
    int code=0;
    try{
        colorTable();
        wstring cmd=argc>1?argv[1]:L"";
        if(cmd==L"--test")tests(argc>2?base/argv[2]:uniqueFolder("runs",L"tests"));
        else if(cmd==L"--ui-test")ui::uiTest(argc>2?base/argv[2]:uniqueFolder("runs",L"ui"));
        else if(cmd==L"--solve"&&argc>=4){
            int n=argc>4?stoi(argv[4]):64,side=argc>7?stoi(argv[7]):96;
            int mat=argc>6?stoi(argv[6]):1;
            check(mat>=1&&mat<=3&&n>0&&n<=512&&side>=8&&side<=256,"Invalid solver parameters");
            wstring method=argc>5?argv[5]:L"panels";
            check(method==L"panels"||method==L"strokes"||method==L"rail","Choose panels, strokes or rail");
            Grid t=readImage(base/argv[2],side);
            if(method==L"rail")steer(t,base/argv[3],n,mat);
            else design(t,base/argv[3],n,method==L"strokes",mat);
        }else if(cmd==L"--render"&&argc>=4){
            int count=argc>4?stoi(argv[4]):3000,step=argc>5?stoi(argv[5]):2;
            check(count>=1&&count<=1000000&&step>0&&step<=20&&400%step==0,"Invalid sampling parameters");
            render(load(base/argv[2]),base/argv[3],count,step);
        }else if(cmd.empty())code=desktop(inst);
        else throw runtime_error("Invalid command. See README.");
    }catch(exception& ex){
        if(argc==1)MessageBoxA(nullptr,ex.what(),"PrismLab",MB_ICONERROR);
        else ofstream("errors.log",ios::app)<<ex.what()<<endl;
        code=1;
    }
    LocalFree(argv);GdiplusShutdown(token);return code;
}
