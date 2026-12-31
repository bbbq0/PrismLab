#pragma once
#include "optics.hpp"
#include <future>
// A placement occupies a rectangle on a horizontal optical rail.
// Its local x axis follows the incident chief ray.
struct Tile {double x,y,w,h,yaw;};
struct Region {int x,y,u,v;};
struct Integral {
    int stride; vector<V> sum;
    Integral(const Grid& g):stride(g.w+1),sum(stride*(g.h+1)){
        for(int y=1;y<=g.h;++y)for(int x=1;x<=g.w;++x){
            int j=y*stride+x;
            sum[j]=g.a[(y-1)*g.w+x-1]+sum[j-1]+sum[j-stride]-sum[j-stride-1];
        }
    }
    double score(Region r)const{
        V total=sum[r.u+r.v*stride]+sum[r.x+r.y*stride]-sum[r.x+r.v*stride]-sum[r.u+r.y*stride];
        return total.norm2()/((r.u-r.x)*(r.v-r.y));
    }
};
// Best-first binary segmentation, maximizing the reduction in linear XYZ squared error.
vector<Tile> panels(const Grid& g,int budget){
    Integral data(g);
    struct Split {Region rect,a,b;double gain=-1;};
    auto choose=[&](Region r){
        Split best{r,r,r};
        auto test=[&](Region a,Region b){
            double gain=data.score(a)+data.score(b)-data.score(r);
            if(gain>best.gain)best={r,a,b,gain};
        };
        for(int x=r.x+1;x<r.u;x++)test({r.x,r.y,x,r.v},{x,r.y,r.u,r.v});
        for(int y=r.y+1;y<r.v;y++)test({r.x,r.y,r.u,y},{r.x,y,r.u,r.v});
        return best;
    };
    vector<Split> leaves{choose({0,0,g.w,g.h})};
    while(int(leaves.size())<budget){
        auto it=max_element(leaves.begin(),leaves.end(),[](auto& a,auto& b){return a.gain<b.gain;});
        if(it->gain<1e-10)break;
        auto a=it->a,b=it->b;
        *it=choose(a); leaves.push_back(choose(b));
    }
    vector<Tile> result;
    for(auto& s:leaves){
        auto r=s.rect;if(data.score(r)<1e-10)continue;
        double w=r.u-r.x,h=r.v-r.y;
        result.push_back({(r.x+r.u)*.5,(r.y+r.v)*.5,min(w,h),max(w,h),w>h?90.:0.});
    }
    return result;
}
bool overlap(Tile a,Tile b){
    V d{a.x-b.x,a.y-b.y};
    V e=dir(a.yaw),f=cross(Z,e),u=dir(b.yaw),v=cross(Z,u);
    for(V n:{e,f,u,v}){
        double r=abs(dot(e,n))*a.w+abs(dot(f,n))*a.h+abs(dot(u,n))*b.w+abs(dot(v,n))*b.h;
        if(2*abs(dot(d,n))>=r-1e-7)return false;
    }
    return true;
}
// Search over discrete component sizes and continuous poses for line art.
vector<Tile> strokes(const Grid& g,int limit){
    mt19937 rng(123);
    vector<double> weight;for(V v:g.a)weight.push_back(v.norm2());
    vector<Tile> out;
    auto uniform=[&](){return generate_canonical<double,32>(rng);};
    auto visit=[&](Tile t,auto fn){
        V u=dir(t.yaw),v=cross(Z,u);
        int r=int(ceil(.5*hypot(t.w,t.h)+1));
        for(int y=max(0,int(t.y)-r);y<min(g.h,int(t.y)+r+1);++y)
        for(int x=max(0,int(t.x)-r);x<min(g.w,int(t.x)+r+1);++x){
            V p{x+.5-t.x,y+.5-t.y};
            if(abs(dot(u,p))<=t.w*.5&&abs(dot(v,p))<=t.h*.5)fn(y*g.w+x);
        }
    };
    for(int k=0;k<limit;k++){
        if(accumulate(weight.begin(),weight.end(),0.)<1e-9)break;
        discrete_distribution<int> sample(weight.begin(),weight.end());
        double best=0;Tile winner{};
        auto test=[&](Tile t){
            if(t.w<.85||t.h<1||t.h<t.w)return;
            for(auto& o:out)if(overlap(t,o))return;
            V sum;int n=0;
            visit(t,[&](int j){sum+=g.a[j];n++;});
            double gain=sum.norm2()/max(double(n),t.w*t.h);
            if(gain>best){best=gain;winner=t;}
        };
        for(int i=0;i<1100;i++){
            int j=sample(rng);double w=1+floor(uniform()*4);
            double h=w*pow(1+max(g.w,g.h)/w,uniform());
            test({j%g.w+.5,j/g.w+.5,w,h,uniform()*180});
        }
        for(double delta:{4.,2.,1.,.5,.25})for(int i=0;i<60;i++){
            Tile t=winner;auto move=[&](){return delta*(uniform()-.5);};
            t.x+=move();t.y+=move();t.w+=move();t.h+=move();t.yaw+=move()*4;
            test(t);
        }
        if(best<1e-10)break;
        out.push_back(winner);visit(winner,[&](int j){weight[j]=0;});
    }
    return out;
}
constexpr int primaries[]={638,525,460};
void station(Scene& s,Tile t,int type){
    // Incoming beam is horizontal. Local z in the section maps to world up.
    V e=dir(t.yaw);
    double leg=t.w*.98;
    V c{t.x,t.y,40+leg*.5};
    Optic o;
    if(type==3){
        o.kind=Mirror;o.size={1.39*t.w,.989*t.h,.004*t.w};
        o.angles={t.yaw,45,0};o.center=c+(e+Z).unit()*(o.size.z*.5);
    }else{
        o.kind=Right;o.mat=type;o.angles={t.yaw,0,90};o.center=c;o.size={leg,leg,.99*t.h};
    }
    s.parts.push_back(o);
    for(int nm:primaries)s.lamps.push_back({c-e*(.497*t.w),{t.yaw,0,0},.978*t.h,.97*t.w,0,0,nm,1});
}
struct Fit {Scene scene; double error=0,initial=0;};
double area(const Scene& s,const Grid& g){return s.width*s.height/(g.w*g.h)*1e-6;}
double difference(const Grid& target,const Grid& actual,double scale){
    double sse=0,base=0;
    for(size_t j=0;j<target.a.size();j++){
        sse+=(target.a[j]-actual.a[j]*scale).norm2();base+=target.a[j].norm2();
    }
    return sqrt(sse/max(base,1e-30));
}
void sampleLamp(Engine& tr,const Lamp& l,int density){
    double px=sqrt(area(tr.s,tr.g)*1e6);
    int w=max(1,int(ceil(l.width/px*density))),h=max(1,int(ceil(l.height/px*density)));
    tr.lamp(l,1,5,w,h);
}
Fit fitPowers(Scene s,const Grid& target,int density=6);
Fit solve(const Grid& target,int budget,bool lines,int type){
    Scene s;double pitch=600./max(target.w,target.h);s.width=pitch*target.w;s.height=pitch*target.h;
    auto tiles=lines?strokes(target,budget):panels(target,budget);
    for(auto t:tiles){
        t.x=t.x*pitch-s.width*.5;t.y=t.y*pitch-s.height*.5;t.w*=pitch;t.h*=pitch;
        station(s,t,type);
    }
    if(tiles.empty())s.lamps.push_back({{0,0,50},{0,90,0},1,1,0,0,525,0});
    s.prepare();
    return fitPowers(move(s),target);
}
Fit fitPowers(Scene s,const Grid& target,int density){
    // Full-scene unit-power responses include ghosts and inter-component occlusion.
    struct Column{vector<pair<int,V>> pixels;double norm=0;};
    vector<Column> A(s.lamps.size());
    Grid field(target.w,target.h);double scale=1/area(s,field);
    int workers=A.size()>=24?4:1;
    auto traceColumns=[&](int worker){
        Grid scratch(target.w,target.h);
        for(size_t i=worker;i<A.size();i+=workers){
            Engine tr{s,scratch,{}};sampleLamp(tr,s.lamps[i],density);
            auto& c=A[i];
            for(int j=0;j<int(scratch.a.size());j++)if(scratch.flux[j]>0){
                V v=scratch.a[j]*scale;c.pixels.emplace_back(j,v);c.norm+=v.norm2();
                scratch.a[j]={};scratch.flux[j]=0;
            }
        }
    };
    vector<future<void>> jobs;
    for(int i=1;i<workers;i++)jobs.push_back(async(launch::async,traceColumns,i));
    traceColumns(0);
    for(auto& job:jobs)job.get();
    for(auto& lamp:s.lamps)lamp.watts=0;
    // Nonnegative coordinate descent with exact scalar minimizers.
    double initial=0;
    for(int cycle=0;cycle<60;cycle++){
        for(size_t i=0;i<A.size();i++){
            auto& c=A[i]; if(c.norm<1e-18)continue;
            double step=0;
            for(auto& [j,v]:c.pixels)step+=dot(v,target.a[j]-field.a[j]);
            double& power=s.lamps[i].watts;
            step=max(-power,step/c.norm);power+=step;
            for(auto& [j,v]:c.pixels)field.a[j]+=v*step;
        }
        if(!cycle)initial=difference(target,field,1);
    }
    return {s,difference(target,field,1),initial};
}
