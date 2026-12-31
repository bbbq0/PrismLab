#pragma once
#define STEER_AVAILABLE 1

// The sources stay fixed. Each body slides along a horizontal beam and
// rotates about it. A right-angle prism redirects the beam by TIR, or a
// front-surface mirror can do the same job. The detector is the z=0 plane.
namespace rails {
constexpr double spacing=84, height=320, apertureY=18.75, apertureZ=37.5;
struct Pose {
    double railY, x, aimY;
    double tilt()const {return atan2(aimY-railY,height);}
};

Optic place(Pose p,int type){
    Optic o;
    o.center={p.x,p.railY,height};
    double a=p.tilt();
    if(type!=3){
        o.kind=Right; o.mat=type;
        o.size={50,50,50}; o.angles={0,0,90+a/rad};
    }else{
        // In the deflection plane f points back toward the rail from the
        // desired spot. Choose the front plane through the rotation axis.
        V f{0,-sin(a),cos(a)}, n=(X+f).unit(), e=(X-f).unit();
        V y=cross(n,e);
        double yaw=atan2(e.y,e.x)/rad;
        V b=cross(Z,dir(yaw));
        o.angles={yaw,asin(-e.z)/rad,atan2(dot(y,cross(e,b)),dot(y,b))/rad};
        o.kind=Mirror; o.size={75,50,3}; o.center+=n*(o.size.z*.5);
    }
    o.prepare();
    return o;
}

struct Search {
    const Grid& target;
    int type;
    double pitch;
    Scene blank;
    Search(const Grid& t,int material):target(t),type(material),pitch(600./max(t.w,t.h)){
        blank.width=t.w*pitch;
        blank.height=t.h*pitch;
    }
    void add(Scene& s,Pose p)const{
        s.parts.push_back(place(p,type));
        for(int nm:primaries)
            s.lamps.push_back({{-375,p.railY,height},{},apertureY,apertureZ,0,0,nm,1});
    }
    Fit fit(const vector<Pose>& bank,int density)const {
        Scene s=blank;
        for(auto p:bank)add(s,p);
        return fitPowers(move(s),target,density);
    }
    Grid projection(const Scene& s,int density)const {
        Grid g(target.w,target.h);
        simulate(s,g,1,5,nullptr,{},density);
        double k=1/area(s,g);
        for(auto& v:g.a)v=v*k;
        return g;
    }

    // Estimate the best translation and tilt on each unused rail. At
    // normal entrance and exit the chief-ray geometry is achromatic.
    // An input offset (u,v) in the yz aperture maps to a parallelogram
    // with x'=x+u*sin(a)-v*cos(a), y'=aimY+u+v*tan(a).
    Pose seed(double railY,const Grid& residual)const {
        Pose best{railY,0,0};
        double high=0;
        for(int iy=0;iy<target.h;iy++){
            double aim=(iy+.5)*pitch-blank.height*.5;
            double slope=(aim-railY)/height, sec=sqrt(1+slope*slope);
            int row[55],offset[55],count=0;
            for(int j=0;j<11;j++)for(int i=0;i<5;i++){
                double u=(i-2)*apertureY/5,v=(j-5)*apertureZ/11;
                int dx=int(round((u*slope-v)/(sec*pitch)));
                int y=iy+int(round((u+v*slope)/pitch));
                if(y>=0&&y<target.h){row[count]=y*target.w; offset[count++]=dx;}
            }
            for(int ix=0;ix<target.w;ix++){
                if(peak(residual.a[iy*target.w+ix])<=0)continue;
                V sum;
                // Check horizontal boundaries explicitly even for very thin targets.
                for(int j=0;j<count;j++){
                    int x=ix+offset[j];
                    if(x>=0&&x<target.w)sum+=residual.a[row[j]+x];
                }
                double score=V{max(0.,sum.x),max(0.,sum.y),max(0.,sum.z)}.norm2()*sec;
                if(score>high){best={railY,(ix+.5)*pitch-blank.width*.5,aim};high=score;}
            }
        }
        return best;
    }

    // Trace the actual candidate through the assembled scene. A 525 nm
    // pilot supplies its spatial response. With the response fixed, the
    // best nonnegative XYZ amplitude has a closed-form reduction in SSE.
    // The final powers are always fitted jointly with all wavelengths.
    double refine(Scene& s,Pose& p,const Grid& residual,Grid& scratch)const {
        Lamp pilot=s.lamps[s.lamps.size()-2];
        pilot.watts=1;
        double high=-1;
        auto visit=[&](Pose q){
            if(abs(q.x)>blank.width*.5||abs(q.aimY)>blank.height*.5)return;
            s.parts.back()=place(q,type);
            Engine tr{s,scratch,{}};
            sampleLamp(tr,pilot,4);
            V sum; double norm=0;
            for(size_t j=0;j<scratch.a.size();j++){
                double w=scratch.flux[j];
                if(w<=0)continue;
                sum+=residual.a[j]*w;
                norm+=w*w;
                scratch.flux[j]=0; scratch.a[j]={};
            }
            double gain=V{max(0.,sum.x),max(0.,sum.y),max(0.,sum.z)}.norm2()/max(1e-30,norm);
            if(gain>high){high=gain;p=q;}
        };
        visit(p);
        for(double step:{1.,.5,.25,.125}){
            Pose c=p;
            for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++)
                if(x||y)visit({c.railY,c.x+x*step*pitch,c.aimY+y*step*pitch});
        }
        return high;
    }

    vector<Pose> select(vector<Pose> remaining)const {
        vector<Pose> chosen;
        Grid residual=target, scratch(target.w,target.h);
        Scene s=blank;
        while(!remaining.empty()){
            int winner=0;double high=-1;
            for(int j=0;j<int(remaining.size());j++){
                Pose& p=remaining[j];
                p=seed(p.railY,residual);
                add(s,p);
                double gain=refine(s,p,residual,scratch);
                if(gain>high){high=gain;winner=j;}
                s.parts.pop_back(); s.lamps.resize(s.lamps.size()-3);
            }
            chosen.push_back(remaining[winner]);
            remaining.erase(remaining.begin()+winner);
            if(remaining.empty())break;
            s=fit(chosen,4).scene;
            residual=projection(s,4);
            for(size_t k=0;k<residual.a.size();k++)residual.a[k]=target.a[k]-residual.a[k];
        }
        sort(chosen.begin(),chosen.end(),[](Pose a,Pose b){return a.railY<b.railY;});
        return chosen;
    }
};
}

double steer(const Grid& target,Path out,int limit,int material){
    check(limit>=1&&limit<=8&&material>=1&&material<=3,"Rail mode takes 1 to 8 optics and material 1 to 3");
    rails::Search search(target,material);
    vector<rails::Pose> start;
    for(int i=0;i<limit;i++){
        double y=(i-.5*(limit-1))*rails::spacing;
        start.push_back({y,0,y});
    }
    auto baseline=search.fit(start,7);
    auto before=search.projection(baseline.scene,13);
    double oldError=difference(target,before,1);
    auto bank=search.select(start);
    auto result=search.fit(bank,7);
    if(result.error>baseline.error){
        result=baseline; bank=start;
    }
    double finalError=writeDesign(result,target,out,"rail");
    save(baseline.scene,out/"baseline.scene");
    png(out/"baseline.png",before.w,before.h,rgb(before,1));
    // Freeze the optimized source powers while returning the optics to
    // zero translation and tilt. This comparison isolates the geometry.
    Scene neutral=baseline.scene;
    neutral.lamps=result.scene.lamps;
    save(neutral,out/"neutral.scene");
    Grid fixed=search.projection(neutral,13);
    png(out/"neutral.png",fixed.w,fixed.h,rgb(fixed,1));
    ofstream report(out/"report.txt",ios::app);
    report<<"relative_XYZ_L2_neutral_pose_refit "<<oldError<<"\n"
          <<"relative_XYZ_L2_neutral_pose_fixed_power "<<difference(target,fixed,1)<<"\n";
    ofstream f(out/"rail.csv");
    f<<"rail,axis_x_mm,axis_y_mm,axis_z_mm,rotation_about_x_deg,aim_y_mm,W_638,W_525,W_460\n"<<setprecision(12);
    for(int i=0;i<limit;i++){
        auto p=bank[i];
        f<<i+1<<","<<p.x<<","<<p.railY<<","<<rails::height<<","<<p.tilt()/rad<<","<<p.aimY;
        for(int k=0;k<3;k++)f<<","<<result.scene.lamps[3*i+k].watts;
        f<<"\n";
    }
    check(bool(f)&&bool(report),"Rail export failed");
    return finalError;
}

void steerTest(Path out){
    fs::create_directories(out);
    // Six separate raster dashes, drawn without consulting any ray paths.
    Grid target(96,72);
    const V colors[]={{1,.08,.04},{1,.44,.04},{.5,1,.06},{.02,1,.6},{.05,.3,1},{.6,.04,1}};
    for(int i=0;i<6;i++){
        int x0=23+20*min(i,5-i),y0=7+11*i;
        for(int y=y0;y<y0+3;y++)for(int x=x0;x<x0+6;x++)
            target.a[y*target.w+x]=XYZ(colors[i]);
    }
    png(out/"dashes.png",target.w,target.h,rgb(target,1));
    double score=steer(readImage(out/"dashes.png",96),out,6,1);
    check(score<.2,"Rail placement did not match dashes");
    auto a=load(out/"baseline.scene"),b=load(out/"layout.scene");
    check(a.lamps.size()==18&&b.lamps.size()==18,"Wrong rail source count");
    rails::Search ref(target,1);
    check(score<difference(target,ref.projection(a,13),1)*.5,"Rail placement did not improve the power-only fit");
    for(int i=0;i<18;i++)
        check((a.lamps[i].p-b.lamps[i].p).norm2()==0&&(a.lamps[i].angles-b.lamps[i].angles).norm2()==0,
              "Rail source moved");
    for(int type:{1,2,3}){
        rails::Search search(target,type);
        Scene s=search.blank;
        search.add(s,{-85,100,75});
        Grid g(240,180);
        auto e=simulate(s,g,1,5,nullptr,{},5);
        V center;
        for(int j=0;j<g.w*g.h;j++){
            V p{(j%g.w+.5)*s.width/g.w-s.width*.5,(j/g.w+.5)*s.height/g.h-s.height*.5};
            center+=p*(g.flux[j]/max(1e-20,e.detected));
        }
        check(e.detected>1.9&&abs(e.error())<1e-9&&(center-V{100,75}).len()<1.5,"Off-axis rail ray test");
    }
}
