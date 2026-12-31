#pragma once
#include <windowsx.h>
#include <deque>
#include <tuple>

namespace ui {
using Clock=chrono::steady_clock;
double seconds(){return chrono::duration<double>(Clock::now().time_since_epoch()).count();}
wstring fmt(double x,int digits=1){wostringstream s;s<<fixed<<setprecision(digits)<<x;return s.str();}
wstring wide(string s){return wstring(s.begin(),s.end());}
constexpr unsigned bg=0x0c1019,card=0x151c28,raised=0x212d3e,edge=0x304055,ink=0xf1f6fc,
    dim=0xa4b6ca,soft=0x788ca7,mint=0x75ebcd,purple=0xaca3ff,hot=0xfbb777;
Color col(unsigned c,int alpha=255){return Color((unsigned(alpha)<<24)|c);}
struct Box2 {
    float x=0,y=0,w=0,h=0;
    bool has(float a,float b)const{return a>=x&&b>=y&&a<x+w&&b<y+h;}
    RectF rect()const{return {x,y,w,h};}
};
struct Canvas {
    Graphics& g;
    FontFamily face{L"Segoe UI"};
    FontFamily mono{L"Consolas"};
    void text(Box2 b,wstring s,float size=14,unsigned color=ink,int weight=0,int align=0,bool num=false){
        SolidBrush brush(col(color));Font font(num?&mono:&face,size,weight?FontStyleBold:FontStyleRegular,UnitPixel);
        StringFormat sf;sf.SetAlignment(StringAlignment(align));sf.SetLineAlignment(StringAlignmentCenter);
        sf.SetFormatFlags(StringFormatFlagsNoWrap);sf.SetTrimming(StringTrimmingEllipsisCharacter);
        g.DrawString(s.c_str(),-1,&font,b.rect(),&sf,&brush);
    }
    void fill(Box2 b,unsigned color,float radius=0,int alpha=255){
        SolidBrush brush(col(color,alpha));
        if(radius<=0){g.FillRectangle(&brush,b.rect());return;}
        GraphicsPath p;float d=min({2*radius,b.w,b.h});
        p.AddArc(b.x,b.y,d,d,180,90);p.AddArc(b.x+b.w-d,b.y,d,d,270,90);
        p.AddArc(b.x+b.w-d,b.y+b.h-d,d,d,0,90);p.AddArc(b.x,b.y+b.h-d,d,d,90,90);
        p.CloseFigure();g.FillPath(&brush,&p);
    }
    void rule(float x,float y,float u,float v,unsigned c,float w=1,int a=255){
        Pen pen(col(c,a),w);g.DrawLine(&pen,x,y,u,v);
    }
    void dotAt(float x,float y,float r,unsigned c,int a=255){
        SolidBrush b(col(c,a));g.FillEllipse(&b,x-r,y-r,2*r,2*r);
    }
    void bitmap(Box2 r,vector<unsigned>& pixels,int w,int h){
        if(w<=0||h<=0||pixels.empty())return;
        Bitmap b(w,h,4*w,PixelFormat32bppARGB,(BYTE*)pixels.data());
        g.SetInterpolationMode(InterpolationModeBilinear);g.DrawImage(&b,r.rect());
    }
};
struct Photo {
    vector<unsigned> pixels;
    int w=0,h=0,serial=0;
    bool table=false,fine=false;
    Energy e;
    Scene scene;
    Camera camera;
    double maxLux=0,ms=0;
};
Photo preview(Scene s,Camera cam,bool table,bool fine,int serial){
    auto t=seconds();Photo f;
    f.serial=serial;f.table=table;f.fine=fine;f.camera=cam;
    bool many=s.lamps.size()>8;
    int side=fine?(table?600:800):(table?280:440);
    f.w=max(1,int(round(side*cam.span/max(cam.span,cam.vert))));
    f.h=max(1,int(round(side*cam.vert/max(cam.span,cam.vert))));
    Grid g(f.w,f.h);
    int count=many?clamp((fine?180000:12500)/int(s.lamps.size()),12,3000):
        (fine?(table?740:64):(table?180:18));
    if(!many&&all_of(s.lamps.begin(),s.lamps.end(),[](const Lamp& l){return l.nm!=0;}))count*=22;
    count=max(3,int(count/sqrt(many?1.:s.lamps.size())));
    for(auto& l:s.lamps)if(l.nm==0&&many)count=min(count,8);
    if(table){
        f.e=parallelTrace(s,g,count,fine?5:10,nullptr,{},fine?1e-6:8e-4);
        f.maxLux=0;for(V v:g.a)f.maxLux=max(f.maxLux,683*v.y/area(s,g));
        g=blur(move(g),fine?10:3);
    }else{
        Grid scratch(1,1);
        f.e=parallelTrace(s,scratch,count,fine?5:10,&g,cam,fine?5e-5:1e-3);
        g=blur(move(g),1);
    }
    double gain=s.exposure*(table?1./area(s,g):950.*800/f.w);
    f.pixels.reserve(g.a.size());
    for(auto xyz:g.a){
        V v=linearRGB(xyz)*gain;
        // Soft shoulder for the live display. Numerical outputs never use this curve.
        double u=max(0.,peak(v));v=v/(1+u*.78);
        f.pixels.push_back(pixel(v+V{.0012,.0021,.005},1));
    }
    f.scene=move(s);f.ms=1000*(seconds()-t);return f;
}
enum Action{Open=1,Save,Export,FitImage,Preset0,Preset1,Preset2,Table,Paths,Play,Pos,
    Add,AddLight,Choose,DeletePart,Material,LightMode,Undo,ResetView,Hide,ToggleFit,Pick,
    Method0,Method1,Method2,Type1,Type2,Type3,Solve,Report,Example,Expose,Count,
    P0=60,P1,P2,A0,A1,A2,D0,D1,D2,D3,Lambda,Power,Rho,Handle=200};
struct Hit {Box2 r;int id;double lo=0,hi=0,val=0;bool bar=false;};
struct Outcome{Path out;bool solved=false;double err=0;};
struct App {
    HWND wnd=nullptr,edit=nullptr;
    WNDPROC editProc=nullptr;
    int pw=1300,ph=850,preset=1,sel=0,method=2,budget=6,type=1;
    float W=1300,H=850,scale=1,mx=-1,my=-1;
    Scene scene=demo(1);Camera cam{};
    vector<Hit> hits;
    deque<Scene> undoStack;
    int serial=1,editId=0;
    bool table=true,playing=false,show=true,fit=false,dirty=true,refine=false,dragging=false;
    double angle=180,last=0,until=0,changed=0;
    wstring note;bool error=false;
    Hit grabbed{};float grabX=0,grabY=0;V origin;Camera oldCam;
    Box2 screen{};
    Photo photo;
    future<Photo> painting;
    future<Outcome> task;
    Path target,result;
    vector<unsigned> thumb;int tw=0,th=0;
    double score=-1;
    bool busy()const{return task.valid();}
    int parts()const{return int(scene.parts.size());}
    bool isLamp()const{return sel>=parts();}
    Lamp& lamp(){return scene.lamps[sel-parts()];}
    Optic& optic(){return scene.parts[sel];}
    void invalidate(){if(wnd)InvalidateRect(wnd,nullptr,FALSE);}
    void say(wstring msg,bool bad=false){note=msg;error=bad;until=seconds()+5;invalidate();}
    void remember(){
        undoStack.push_back(scene);if(undoStack.size()>40)undoStack.pop_front();
    }
    void touch(){
        dirty=true;refine=false;++serial;changed=seconds();invalidate();
    }
    Camera camera()const{
        Camera c=cam;if(table)c={};
        c.span=scene.width*(table?1:cam.span/600);c.vert=scene.height*c.span/scene.width;
        return c;
    }
    void replace(Scene s,int k=-1){
        scene=move(s);sel=0;cam={};playing=false;table=scene.mode==3;show=true;
        preset=k;angle=180;undoStack.clear();photo={};touch();
    }
    void change(Scene s){
        try{s.prepare();validateScene(s);scene=move(s);touch();if(error)until=0;}
        catch(const exception& e){say(wide(e.what()),true);}
    }
    void pick(Path file){
        auto t=readImage(file,96);tw=t.w;th=t.h;thumb=rgb(t,1);target=file;result.clear();score=-1;invalidate();
    }
    void tick(){
        if(busy()&&task.wait_for(chrono::seconds(0))==future_status::ready){
            try{
                auto o=task.get();
                if(o.solved){
                    replace(load(o.out/"layout.scene"));result=o.out;score=o.err;show=false;fit=true;
                    say(L"Layout loaded. Open the report for measurements and placements.");
                }else{
                    say(L"Rendered to "+o.out.filename().wstring());
                    ShellExecuteW(wnd,L"open",o.out.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
                }
            }catch(const exception& e){say(wide(e.what()),true);}
        }
        double now=seconds();
        if(painting.valid()&&painting.wait_for(chrono::seconds(0))==future_status::ready){
            try{
                auto p=painting.get();
                if(p.serial==serial||playing||dragging){photo=move(p);invalidate();}
            }catch(const exception& e){say(wide(e.what()),true);playing=false;}
        }
        if(until>0&&now>until){until=0;invalidate();}
        if(playing&&!painting.valid()&&now-last>.035){
            angle=fmod(angle+min(.14,now-last)*26,360.);last=now;
            Scene s=scene;orbit(s,angle);
            try{validateScene(s);scene=move(s);touch();}
            catch(...){playing=false;say(L"Orbit blocked by an optic.",true);}
        }
        if(!painting.valid()&&(dirty||(refine&&!playing&&!dragging&&now-changed>.24))){
            bool fine=!dirty;
            painting=async(launch::async,preview,scene,camera(),table,fine,serial);
            dirty=false;refine=!fine;
        }
    }
    wstring name(int i){
        if(i<parts()){
            static const wchar_t* kinds[]={L"Triangle",L"Hexagon",L"Block",L"Right angle",L"Mirror"};
            return to_wstring(i+1)+L"   "+kinds[scene.parts[i].kind];
        }
        auto& l=scene.lamps[i-parts()];
        return L"Lamp "+to_wstring(i-parts()+1)+(l.nm?L"   "+to_wstring(l.nm)+L" nm":L"   Broadband");
    }
    void button(Canvas& c,Box2 r,int id,wstring label,bool active=false,bool main=false,bool enabled=true,float sz=13){
        bool hover=r.has(mx,my);
        if(enabled)hits.push_back({r,id});
        c.fill(r,!enabled?0x1b2432:main?(hover?0x9ff7df:mint):active?0x20453f:hover?edge:raised,6);
        c.text(r,label,sz,!enabled?soft:main?bg:active?mint:ink,1,1);
    }
    void slider(Canvas& c,float x,float y,float w,int id,wstring label,double val,double lo,double hi,int digits=1,wstring suffix=L""){
        Box2 box{x+84,y,w-162,29};
        c.text({x,y,84,29},label,13,dim);
        float a=x+84,b=x+w-78,m=a+(b-a)*float(clamp((val-lo)/(hi-lo),0.,1.));
        c.rule(a,y+15,b,y+15,edge,3);c.rule(a,y+15,m,y+15,mint,2);
        c.dotAt(m,y+15,box.has(mx,my)?5.f:3.6f,mint);
        Box2 num{b+7,y+2,71,25};
        if(num.has(mx,my))c.fill(num,edge,4);
        c.text(num,fmt(val,digits)+suffix,13,ink,0,2,true);
        hits.push_back({box,id,lo,hi,val,true});
        hits.push_back({num,-id,lo,hi,val});
    }
    void inspector(Canvas& c,float x,float w){
        auto title=[&](float y,const wchar_t* s){c.text({x,y,w,25},s,11,soft,1);};
        title(80,L"SCENE OBJECTS");
        button(c,{x,111,w-44,33},Choose,name(sel)+L"    ▾");
        button(c,{x+w-37,111,37,33},DeletePart,L"−",false,false,!isLamp()||scene.lamps.size()>1,19);
        button(c,{x,151,(w-7)*.5f,31},Add,L"+  Optic  ▾");
        button(c,{x+(w+7)*.5f,151,(w-7)*.5f,31},AddLight,L"+  Lamp");
        bool light=isLamp(),three=scene.mode==3;
        bool mirror=!light&&optic().kind==Mirror;
        title(195,light?L"SOURCE":L"OPTICAL MATERIAL");
        button(c,{x,222,w,31},light?LightMode:Material,
            light?(lamp().nm?L"Single wavelength   ⇄":L"Equal energy   380–780 nm   ⇄"):
            (mirror?L"Specular mirror":optic().mat==1?L"N-BK7   ·   Crown   ⇄":L"N-SF11   ·   Flint   ⇄"),true,false,!mirror);
        float y=262;
        auto slide=[&](int id,const wchar_t* l,double v,double a,double b,int digits=1,wstring unit=L""){
            slider(c,x,y,w,id,l,v,a,b,digits,unit);y+=30;
        };
        if(light){
            if(lamp().nm)slide(Lambda,L"Color",lamp().nm,380,780,0,L" nm");
            slide(Power,L"Power",lamp().watts*1000,0,500,2,L" mW");
        }else if(mirror)slide(Rho,L"Reflect",optic().rho*100,0,100,1,L"%");
        V p=light?lamp().p:optic().center,a=light?lamp().angles:optic().angles;
        title(y+3,L"POSITION   /   mm");y+=29;
        slide(P0,L"X",p.x,-scene.width*.7,scene.width*.7);slide(P1,L"Y",p.y,-scene.height*.7,scene.height*.7);
        if(three)slide(P2,L"Z",p.z,0,450);
        title(y+3,L"ORIENTATION");y+=29;
        slide(A0,L"Yaw",remainder(a.x,360.),-180,180,1,L"°");
        if(three){slide(A1,L"Pitch",a.y,-90,90,1,L"°");slide(A2,L"Roll",a.z,-180,180,1,L"°");}
        title(y+3,light?L"APERTURE   /   FULL ANGLE":L"DIMENSIONS   /   mm");y+=29;
        if(light){
            slide(D0,L"Width",lamp().width,0,150);
            if(three)slide(D1,L"Height",lamp().height,0,150);
            slide(D2,L"Fan",lamp().fan,0,90,1,L"°");
            if(three)slide(D3,L"Spread",lamp().spread,0,90,1,L"°");
        }else{
            slide(D0,L"Base X",optic().size.x,.1,200);
            slide(D1,L"Base Y",optic().size.y,.1,200);
            if(three)slide(D2,L"Depth",optic().size.z,.1,200);
        }
        c.rule(x,H-80,x+w,H-80,edge);
        slider(c,x,H-70,w,Expose,L"Exposure",log2(scene.exposure),-8,8,1,L" EV");
        c.text({x,H-40,w,26},L"Click a value for exact entry",12,soft);
    }
    void inverse(Canvas& c,float x,float w){
        auto label=[&](float y,wstring s){c.text({x,y,w,24},s,11,soft,1);};
        label(80,L"TARGET IMAGE");
        c.fill({x,110,w,142},0x040609,8);
        if(tw){
            float k=min((w-10)/tw,134.f/th);
            c.bitmap({x+(w-k*tw)*.5f,181-k*th*.5f,k*tw,k*th},thumb,tw,th);
        }else c.text({x,110,w,142},L"Choose a PNG, JPEG or BMP",14,dim,0,1);
        button(c,{x,262,w*.56f,33},Pick,L"Open image",false,false,!busy());
        button(c,{x+w*.56f+7,262,w*.44f-7,33},Example,L"Example",false,false,!busy());
        c.text({x,300,w,23},target.filename().wstring(),13,dim);
        label(335,L"PLACEMENT METHOD");
        float d=(w-12)/3;
        for(int i=0;i<3;i++)button(c,{x+i*(d+6),364,d,33},Method0+i,
            i==0?L"Panels":i==1?L"Strokes":L"Rails",method==i,false,!busy());
        c.text({x,404,w,23},method==2?L"Fixed lights and movable stock optics.":method==1?
            L"Rotated strips with local RGB sources.":L"Rectangular patches with local RGB lights.",13,dim);
        c.text({x,426,w,23},method==2?L"Best for a few bright marks.":L"Custom sizes and many sources required.",13,dim);
        label(463,L"OPTICS");
        for(int i=1;i<=3;i++)button(c,{x+(i-1)*(d+6),492,d,33},Type1+i-1,
             i==1?L"N-BK7":i==2?L"N-SF11":L"Mirror",type==i,false,!busy());
        if(!busy())slider(c,x,537,w,Count,method==2?L"Rails":L"Budget",budget,1,method==2?8:192,0);
        button(c,{x,585,w,42},Solve,busy()?L"Computing…":L"Solve placement",false,true,!target.empty()&&!busy(),15);
        if(score>=0){
            c.text({x,638,w,32},L"Relative XYZ error   "+fmt(score*100,2)+L"%",15,mint,1);
            button(c,{x,677,w,37},Report,L"Open placement report   ↗");
        }else{
            c.text({x,642,w,25},L"Long edge up to 96 pixels. The detector",13,dim);
            c.text({x,665,w,25},L"spans 600 mm on its longer side.",13,dim);
        }
        button(c,{x,H-62,w,37},ToggleFit,L"Back to editor");
    }
    void overlay(Canvas& c,Box2 r,const Scene& s,const Camera& a,bool isTable){
        auto pt=[&](V v){v=a.map(v);return PointF(r.x+r.w*float(v.x),r.y+r.h*float(v.y));};
        auto seg=[&](V p,V q,unsigned color,int alpha=90,float width=1){
            auto u=pt(p),v=pt(q);c.rule(u.X,u.Y,v.X,v.Y,color,width,alpha);
        };
        if(!isTable||show){
            for(double i=-s.width*.5;i<=s.width*.5;i+=max(50.,s.width/40))seg({i,-s.height*.5},{i,s.height*.5},0x92b7c2,19);
            for(double i=-s.height*.5;i<=s.height*.5;i+=max(50.,s.height/40))seg({-s.width*.5,i},{s.width*.5,i},0x92b7c2,19);
        }
        if(!show)return;
        if(preset==1)for(int i=0;i<180;i++)seg(dir(i*2.)*286,dir(i*2.+2)*286,0xabc3df,60,1.5f);
        for(int i=0;i<int(s.parts.size());i++){
            const auto& o=s.parts[i];bool focus=i==sel;
            unsigned color=focus?mint:o.kind==Mirror?0xf3d8a3:o.mat==1?0x91cbeb:0xc3afff;
            vector<PointF> rim;
            for(size_t j=0;j<o.rim.size();j++){
                V b=o.rim[j],d=o.rim[(j+1)%o.rim.size()];
                rim.push_back(pt(b+o.thick));
                seg(b+o.thick,d+o.thick,color,focus?255:190,focus?2.f:1.1f);
                if(a.tilt){seg(b-o.thick,d-o.thick,color,110);seg(b+o.thick,b-o.thick,color,130);}
            }
            SolidBrush br(col(color,focus?70:28));c.g.FillPolygon(&br,rim.data(),int(rim.size()));
            auto q=pt(o.center);
            c.dotAt(q.X,q.Y,focus?3.5f:1.8f,color);
            hits.push_back({{q.X-12,q.Y-12,24,24},Handle+i});
        }
        for(int i=0;i<int(s.lamps.size());i++){
            auto& l=s.lamps[i];auto b=BeamFrame(l,s.mode);
            auto q=pt(l.p);bool focus=sel==int(s.parts.size())+i;
            unsigned color=l.nm?(pixel(linearRGB(cie[l.nm]),1)&0xffffff):0xfbf7dc;
            seg(l.p-b.u*(l.width*.5),l.p+b.u*(l.width*.5),color,240,2.8f);
            seg(l.p,l.p+b.d*20,color,185,1.5f);
            c.dotAt(q.X,q.Y,focus?9.f:6.f,focus?mint:color,105);c.dotAt(q.X,q.Y,3.5f,color);
            hits.push_back({{q.X-9,q.Y-9,18,18},Handle+int(s.parts.size())+i});
        }
    }
    void draw(Graphics& g){
        scale=min({pw/1060.f,ph/848.f,max(1.f,min(pw/1320.f,ph/900.f))});
        W=pw/scale;H=ph/scale;g.Clear(col(bg));g.ScaleTransform(scale,scale);
        g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        Canvas c{g};hits.clear();
        float R=W-322; // editor edge
        c.fill({0,0,W,64},card);c.fill({R,65,W-R,H-65},card);
        c.rule(R,64,R,H,edge);c.rule(0,64,W,64,edge);
        c.rule(20,45,35,17,ink,1.7f);c.rule(35,17,50,45,ink,1.7f);c.rule(20,45,50,45,ink,1.7f);
        c.rule(13,32,39,32,ink,1.7f);c.rule(39,32,58,24,0xff9275,2);c.rule(39,32,58,32,mint,2);c.rule(39,32,58,40,purple,2);
        c.text({67,0,145,63},L"PrismLab",23,ink,1);
        c.text({207,1,220,62},L"SPECTRAL OPTICS",11,soft,1);
        button(c,{W-499,15,68,34},Undo,L"Undo",false,false,!undoStack.empty());
        button(c,{W-422,15,75,34},Open,L"Open");
        button(c,{W-338,15,78,34},Save,L"Save as");
        button(c,{W-251,15,95,34},Export,busy()?L"Working…":L"Render",false,false,!busy());
        button(c,{W-147,15,129,34},FitImage,fit?L"Edit layout":L"Match image",false,true);
        button(c,{20,82,111,32},Preset1,L"Orbit  ·  3D",preset==1);
        button(c,{138,82,117,32},Preset2,L"Dispersion",preset==2);
        button(c,{262,82,105,32},Preset0,L"Bench  ·  2D",preset==0);
        button(c,{R-304,82,93,32},Hide,show?L"Hide optics":L"Show optics");
        button(c,{R-203,82,92,32},Paths,L"Ray paths",!table);
        button(c,{R-104,82,84,32},Table,L"Detector",table,false,scene.mode==3);
        Box2 base{20,130,R-40,H-293};
        c.fill(base,0x060a10,9);
        float k=min(base.w/float(scene.width),base.h/float(scene.height));
        float rw=k*float(scene.width),rh=k*float(scene.height);
        screen={base.x+(base.w-rw)*.5f,base.y+(base.h-rh)*.5f,rw,rh};
        auto state=g.Save();g.SetClip(screen.rect());
        if(photo.w)c.bitmap(screen,photo.pixels,photo.w,photo.h);
        if(photo.w&&playing)overlay(c,screen,photo.scene,photo.camera,photo.table);
        else overlay(c,screen,scene,camera(),table);
        g.Restore(state);
        c.fill({base.x+10,base.y+10,239,27},bg,5,220);
        c.dotAt(base.x+23,base.y+23,3.3f,photo.fine?mint:hot);
        c.text({base.x+31,base.y+10,210,27},(table?L"Detector":L"Paths")+wstring(L"  /  ")+
            (photo.fine&&!dirty?L"refined":L"preview")+L"  /  "+fmt(scene.width,0)+L" mm",12,dim,1);
        if(!table)button(c,{base.x+base.w-97,base.y+10,87,28},ResetView,L"Top view");
        if(until>0){
            float w=min(base.w-30,560.f);
            c.fill({base.x+15,base.y+base.h-52,w,37},error?0x522d25:0x164339,7,245);
            c.text({base.x+23,base.y+base.h-52,w-16,37},note,13,ink,1);
        }
        float y=H-148;
        if(preset==1){
            button(c,{20,y,105,33},Play,playing?L"Ⅱ   Pause":L"▶   Orbit",false,true);
            slider(c,146,y+2,R-168,Pos,L"Azimuth",angle,0,360,1,L"°");
        }else{
            c.text({20,y,R-40,30},fmt(scene.width,1)+L" × "+fmt(scene.height,1)+L" mm     /     "+
                to_wstring(parts())+(parts()==1?L" optic":L" optics")+L"     /     "+to_wstring(scene.lamps.size())+
                (scene.lamps.size()==1?L" source channel":L" source channels"),14,dim);
        }
        c.rule(20,H-101,R-20,H-101,edge);
        auto E=photo.e;
        auto info=[&](int i,const wchar_t* label,double v){
            float step=(R-40)/4,x=20+i*step;
            c.text({x,H-97,step,22},label,11,soft,1);
            c.text({x,H-76,step,31},fmt(v*1000,3)+L" mW",16,i==1?mint:ink,0,0,true);
        };
        info(0,L"EMITTED",E.input);info(1,scene.mode==2?L"ESCAPED":L"DETECTED",scene.mode==2?E.escaped:E.detected);
        info(2,L"ABSORBED",E.lost);info(3,L"TRUNCATED",E.cut);
        c.text({20,H-40,R-37,30},table?L"Drag a center to move. Wheel rotates the selection. Render exports raw irradiance and lux.":
            L"Right-drag to orbit. Wheel zooms. Path brightness represents power along each ray.",13,dim);
        if(fit)inverse(c,R+18,286);else inspector(c,R+18,286);
    }
    Path chooseFile(bool saveAs,bool img=false){
        wchar_t buf[32768]={};auto root=fs::absolute("examples").wstring();
        OPENFILENAMEW f{sizeof(f)};f.hwndOwner=wnd;f.lpstrFile=buf;f.nMaxFile=32768;
        f.lpstrInitialDir=root.c_str();
        f.lpstrFilter=img?L"Images\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0All files\0*.*\0\0":L"PrismLab layout\0*.scene\0All files\0*.*\0\0";
        f.lpstrDefExt=img?L"png":L"scene";
        f.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(saveAs?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
        return (saveAs?GetSaveFileNameW(&f):GetOpenFileNameW(&f))?Path(buf):Path();
    }
    int menu(const vector<wstring>& namesList){
        HMENU m=CreatePopupMenu();
        for(int i=0;i<int(namesList.size());i++)AppendMenuW(m,MF_STRING,i+1,namesList[i].c_str());
        POINT p;GetCursorPos(&p);
        int item=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTALIGN,p.x,p.y,0,wnd,nullptr);
        DestroyMenu(m);return item-1;
    }
    void numeric(int id,double v){
        if(!isfinite(v)||abs(v)>1e6)throw runtime_error("Enter a finite value within the scene range.");
        if(id==Count){budget=clamp(int(round(v)),1,method==2?8:192);invalidate();return;}
        Scene s=scene;
        if(id==Pos){angle=fmod(fmod(v,360.)+360.,360.);orbit(s,angle);}
        else if(id==Expose)s.exposure=exp2(clamp(v,-16.,16.));
        else{
            bool l=isLamp();
            V& p=l?s.lamps[sel-parts()].p:s.parts[sel].center;
            V& a=l?s.lamps[sel-parts()].angles:s.parts[sel].angles;
            if(id==P0)p.x=v;if(id==P1)p.y=v;if(id==P2)p.z=v;
            if(id==A0)a.x=v;if(id==A1)a.y=v;if(id==A2)a.z=v;
            if(!l){
                auto& o=s.parts[sel];double bottom=o.lo.z;
                if(id==Rho)o.rho=clamp(v*.01,0.,1.);
                if(id==D0)o.size.x=max(.01,v);
                if(id==D1)o.size.y=max(.01,v);
                if(id==D2)o.size.z=max(.01,v);
                if((id>=A0&&id<=D2)&&s.mode==3){o.prepare();o.center.z+=bottom-o.lo.z;}
            }else{
                auto& light=s.lamps[sel-parts()];
                if(id==D0)light.width=max(0.,v);if(id==D1)light.height=max(0.,v);
                if(id==D2)light.fan=v;if(id==D3)light.spread=v;
                if(id==Power)light.watts=max(0.,v*.001);
                if(id==Lambda)light.nm=clamp(int(round(v)),380,780);
            }
        }
        change(move(s));
    }
    void add(int kind){
        Scene s=scene;bool light=kind==5;
        double z=s.mode==2?s.lamps[0].p.z:20;
        if(light)s.lamps.push_back({{0,0,z},{0,s.mode==2?0.:6.,0},5,4,0,0,0,.02});
        else{
            Optic o;o.kind=Kind(kind);o.size={40,kind==Mirror?3.:kind==Tri?20*sqrt(3.):40.,34};
            s.parts.push_back(o);
        }
        for(int n=0;n<600;n++){
            V p=dir(137.508*n)*(14*sqrt(double(n)));
            if(abs(p.x)>s.width*.48||abs(p.y)>s.height*.48)continue;
            p.z=z;
            if(light)s.lamps.back().p=p;else s.parts.back().center=p;
            s.prepare();
            try{validateScene(s);}catch(...){continue;}
            remember();scene=move(s);sel=parts()+(light?int(scene.lamps.size()):0)-1;
            show=true;touch();return;
        }
        say(L"No free space. Move existing objects first.",true);
    }
    void act(int id){
        if(id!=Play)playing=false;
        if(id>=Preset0&&id<=Preset2){replace(demo(id-Preset0),id-Preset0);fit=false;return;}
        if(id>=Method0&&id<=Method2){
            method=id-Method0;budget=method==2?6:method==1?12:108;result.clear();score=-1;invalidate();return;
        }
        if(id>=Type1&&id<=Type3){type=id-Type1+1;invalidate();return;}
        switch(id){
            case Play: if(preset==1){playing=!playing;last=seconds();touch();}break;
            case Hide:show=!show;break;
            case Table:case Paths:table=id==Table;touch();break;
            case ResetView:cam={};touch();break;
            case FitImage:case ToggleFit:fit=!fit;break;
            case Open:{auto p=chooseFile(false);if(!p.empty()){replace(load(p));fit=false;}}break;
            case Save:{auto p=chooseFile(true);if(!p.empty()){save(scene,p);say(L"Saved "+p.filename().wstring());}}break;
            case Export:{
                if(busy())break;
                auto out=uniqueFolder("runs",L"render");
                task=async(launch::async,[s=scene,out](){
                    int count=s.lamps.size()>8?1000:3000;
                    render(s,out,count,2);return Outcome{out};
                });say(L"Tracing full resolution. The folder opens when the render finishes.");
            }break;
            case Pick:{auto p=chooseFile(false,true);if(!p.empty())pick(p);}break;
            case Example:pick(method==2?"examples/rail/dashes.png":method==0?"examples/sun.png":"examples/star.png");break;
            case Report:if(!result.empty())ShellExecuteW(wnd,L"open",(result/"report.html").c_str(),nullptr,nullptr,SW_SHOWNORMAL);break;
            case Solve:{
                if(busy()||target.empty())break;
                auto out=uniqueFolder("runs",L"fit");
                task=async(launch::async,[p=target,out,m=method,n=budget,t=type](){
                    auto g=readImage(p,96);
                    double err=m==2?steer(g,out,n,t):design(g,out,n,m==1,t);
                    return Outcome{out,true,err};
                });say(L"Searching placements and retracing the fitted layout…");
            }break;
            case Undo:if(!undoStack.empty()){
                scene=move(undoStack.back());undoStack.pop_back();sel=0;touch();
            }break;
            case Choose:{
                vector<wstring> namesList;
                for(int i=0;i<parts()+int(scene.lamps.size());i++)namesList.push_back(name(i));
                int i=menu(namesList);if(i>=0){sel=i;show=true;}
            }break;
            case Add:{int k=menu({L"Triangular prism",L"Hexagonal prism",L"Rectangular block",L"Right-angle prism",L"Mirror"});if(k>=0)add(k);}break;
            case AddLight:add(5);break;
            case DeletePart:
                if(isLamp()&&scene.lamps.size()<2)break;
                if(preset==1&&sel==parts())preset=-1;
                remember();if(isLamp())scene.lamps.erase(scene.lamps.begin()+sel-parts());
                else scene.parts.erase(scene.parts.begin()+sel);
                sel=0;touch();break;
            case Material:remember();optic().mat=3-optic().mat;touch();break;
            case LightMode:remember();lamp().nm=lamp().nm?0:532;touch();break;
        }
        invalidate();
    }
    void endEdit(bool commit){
        if(!editId)return;
        int id=editId;editId=0;wchar_t buf[64];GetWindowTextW(edit,buf,64);
        ShowWindow(edit,SW_HIDE);SetFocus(wnd);
        if(commit)try{
            size_t used=0;double v=stod(buf,&used);check(used==wcslen(buf),"Invalid number");
            if(id!=Count)remember();numeric(id,v);
        }catch(...){say(L"Enter a valid number.",true);}
        invalidate();
    }
    void down(bool right){
        endEdit(true);
        grabX=mx;grabY=my;
        if(right){
            if(!table&&screen.has(mx,my)){
                oldCam=cam;grabbed.id=-500;dragging=true;playing=false;SetCapture(wnd);
            }
            return;
        }
        for(auto i=hits.rbegin();i!=hits.rend();++i)if(i->r.has(mx,my)){
            auto hit=*i;int id=hit.id;
            if(id>=Handle&&(!screen.has(mx,my)||id-Handle>=parts()+int(scene.lamps.size())))continue;
            if(id<0){
                playing=false;editId=-id;auto b=hit.r;
                MoveWindow(edit,int((b.x-30)*scale),int(b.y*scale),int(100*scale),max(20,int(26*scale)),TRUE);
                SetWindowTextW(edit,fmt(hit.val,5).c_str());ShowWindow(edit,SW_SHOW);
                SetFocus(edit);SendMessage(edit,EM_SETSEL,0,-1);return;
            }
            if(hit.bar||id>=Handle){
                playing=false;grabbed=hit;dragging=true;SetCapture(wnd);if(id!=Count)remember();
                if(hit.bar)drag();
                else{sel=id-Handle;origin=isLamp()?lamp().p:optic().center;}
                invalidate();return;
            }
            act(id);return;
        }
    }
    void drag(){
        if(!dragging)return;
        double dx=mx-grabX,dy=my-grabY;auto& h=grabbed;
        if(h.id==-500){
            cam.az=oldCam.az+dx*.36;cam.tilt=clamp(oldCam.tilt+dy*.28,-77.,77.);touch();
        }else if(h.bar){
            numeric(h.id,h.lo+(h.hi-h.lo)*clamp(double(mx-h.r.x)/h.r.w,0.,1.));
        }else{
            Scene s=scene;auto a=camera();V e=dir(a.az);
            V p=origin+e*(dx*a.span/screen.w)+cross(Z,e)*(dy*a.vert/screen.h/cos(a.tilt*rad));
            if(isLamp())s.lamps[sel-parts()].p=p;else s.parts[sel].center=p;
            change(move(s));
        }
    }
    void wheel(int n){
        if(!screen.has(mx,my))return;
        playing=false;
        if(table){
            remember();numeric(A0,(isLamp()?lamp().angles.x:optic().angles.x)+n*3);
        }else{cam.span=clamp(cam.span*pow(.88,n),90.,2500.);touch();}
    }
    void keys(WPARAM k){
        if(GetKeyState(VK_CONTROL)<0){
            if(k=='Z')act(Undo);if(k=='S')act(Save);if(k=='O')act(Open);
        }else if(k==VK_SPACE)act(Play);
        else if(k==VK_DELETE&&!fit)act(DeletePart);
        else if(k==VK_ESCAPE){playing=false;fit=false;invalidate();}
        else if(k==VK_TAB){sel=(sel+1)%(parts()+int(scene.lamps.size()));invalidate();}
    }
};
static App* app;
LRESULT CALLBACK entryProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_KEYDOWN&&(w==VK_RETURN||w==VK_ESCAPE)){app->endEdit(w==VK_RETURN);return 0;}
    if(m==WM_KILLFOCUS&&app->editId)app->endEdit(false);
    return CallWindowProcW(app->editProc,h,m,w,l);
}
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
    auto& a=*app;
    try{
        switch(m){
        case WM_CREATE:
            a.wnd=h;
            a.edit=CreateWindowW(L"EDIT",L"",WS_CHILD|WS_BORDER|ES_AUTOHSCROLL,0,0,10,10,h,nullptr,GetModuleHandle(nullptr),nullptr);
            a.editProc=(WNDPROC)SetWindowLongPtrW(a.edit,GWLP_WNDPROC,(LONG_PTR)entryProc);
            SendMessage(a.edit,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),0);
            SetTimer(h,1,16,nullptr);return 0;
        case WM_TIMER:a.tick();return 0;
        case WM_GETMINMAXINFO:((MINMAXINFO*)l)->ptMinTrackSize={850,690};return 0;
        case WM_SIZE:if(w!=SIZE_MINIMIZED){a.pw=LOWORD(l);a.ph=HIWORD(l);a.invalidate();}return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
            if(a.pw>0&&a.ph>0){
                Bitmap buffer(a.pw,a.ph,PixelFormat32bppPARGB);
                {Graphics g(&buffer);a.draw(g);}
                Graphics dest(dc);dest.DrawImage(&buffer,0,0);
            }
            EndPaint(h,&ps);return 0;
        }
        case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:
            a.mx=GET_X_LPARAM(l)/a.scale;a.my=GET_Y_LPARAM(l)/a.scale;
            if(m==WM_MOUSEMOVE){a.drag();a.invalidate();}
            else a.down(m==WM_RBUTTONDOWN);
            return 0;
        case WM_CAPTURECHANGED:case WM_LBUTTONUP:case WM_RBUTTONUP:
            if(a.dragging){a.dragging=false;a.grabbed={};ReleaseCapture();a.invalidate();}
            return 0;
        case WM_MOUSEWHEEL:a.wheel(GET_WHEEL_DELTA_WPARAM(w)/120);return 0;
        case WM_KEYDOWN:a.keys(w);return 0;
        case WM_CLOSE:if(a.busy()){a.say(L"A render or solve is in progress. Close when it finishes.");return 0;}break;
        case WM_DESTROY:KillTimer(h,1);PostQuitMessage(0);return 0;
        }
    }catch(const exception& e){a.say(wide(e.what()),true);}
    return DefWindowProcW(h,m,w,l);
}
void comparison(Path out){
    constexpr int w=1160,h=842;
    vector<unsigned> pixels(w*h);
    {
        Bitmap bitmap(w,h,w*4,PixelFormat32bppARGB,(BYTE*)pixels.data());
        Graphics g(&bitmap);g.Clear(col(bg));g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);Canvas c{g};
        c.text({30,14,740,45},L"PrismLab    /    Image matching results",25,ink,1);
        c.text({696,14,433,45},L"96 × 72 pixels     ·     600 × 450 mm detector",15,dim,0,2);
        const wchar_t* captions[]={L"Target",L"Retraced projection",L"Absolute RGB error"};
        const wchar_t* methods[]={L"Fixed sources",L"Strokes",L"Panels"};
        const char* files[]={"target.png","prediction.png","error.png"};
        const char* dirs[]={"rail","star","sun"};
        for(int k=0;k<3;k++){
            float x=238+302.f*k;
            c.text({x,61,288,30},captions[k],15,dim,1,1);
        }
        for(int i=0;i<3;i++){
            Path d=Path("examples")/dirs[i];float y=103+232.f*i;
            ifstream r(d/"report.txt");string k;int n=0;double err=-1;
            while(r>>k){if(k=="optics")r>>n;if(k=="relative_XYZ_L2_retrace")r>>err;}
            check(err>=0,"Generate examples with --test examples first.");
            c.fill({26,y,198,216},card,8);
            c.text({42,y+18,170,35},methods[i],19,ink,1);
            c.text({42,y+55,170,28},to_wstring(n)+L" N-BK7 prisms",14,dim);
            c.text({42,y+111,170,47},fmt(err*100,2)+L"%",30,mint,1);
            c.text({42,y+156,170,25},L"Relative XYZ error",14,dim);
            for(int j=0;j<3;j++){
                Bitmap input((d/files[j]).c_str());
                check(input.GetLastStatus()==Ok,"Missing comparison image");
                g.SetInterpolationMode(InterpolationModeNearestNeighbor);g.SetPixelOffsetMode(PixelOffsetModeHalf);
                g.DrawImage(&input,238+302*j,int(y),288,216);g.SetPixelOffsetMode(PixelOffsetModeDefault);
            }
        }
        c.text({26,794,1108,36},L"Each result uses the saved optical layout and a denser ray trace. Scores compare linear XYZ values before display clipping.",14,dim);
    }
    png(out/"comparison.png",w,h,move(pixels));
}
void uiTest(Path out){
    App a;fs::create_directories(out);
    auto snapshot=[&](const char* filename){
        a.photo=preview(a.scene,a.camera(),a.table,true,a.serial);a.dirty=false;
        vector<unsigned> pixels(a.pw*a.ph);
        Bitmap surface(a.pw,a.ph,a.pw*4,PixelFormat32bppARGB,(BYTE*)pixels.data());
        {Graphics g(&surface);a.draw(g);}
        png(out/filename,a.pw,a.ph,move(pixels));
    };
    snapshot("orbit.png");
    a.act(Paths);a.cam.tilt=34;a.cam.az=-15;a.cam.span=710;snapshot("paths.png");
    a.act(Preset0);a.act(AddLight);a.numeric(Lambda,633);
    check(a.scene.lamps.size()==2&&a.lamp().nm==633,"Add or edit light failed");
    a.act(Undo);check(a.scene.lamps.size()==1,"Undo failed");
    a.act(Preset2);a.sel=1;a.act(LightMode);a.pw=1050;a.ph=700;snapshot("source.png");
    a.act(Example);a.fit=true;a.replace(load("examples/rail/layout.scene"));a.show=false;
    a.result="examples/rail";
    {ifstream data(a.result/"report.txt");string key;
     while(data>>key){if(key=="relative_XYZ_L2_retrace"){data>>a.score;break;}}}
    snapshot("match.png");comparison(out);
}
}
int desktop(HINSTANCE inst){
    SetProcessDPIAware();ui::App state;ui::app=&state;
    WNDCLASSW wc{};wc.lpfnWndProc=ui::proc;wc.hInstance=inst;wc.lpszClassName=L"PrismLabNative";
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=LoadIcon(nullptr,IDI_APPLICATION);RegisterClassW(&wc);
    int w=min(1420,GetSystemMetrics(SM_CXSCREEN)-50),h=min(965,GetSystemMetrics(SM_CYSCREEN)-80);
    HWND wnd=CreateWindowW(wc.lpszClassName,L"PrismLab  |  Spectral optics",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        CW_USEDEFAULT,CW_USEDEFAULT,w,h,nullptr,nullptr,inst,nullptr);
    check(wnd!=nullptr,"Window creation failed");
    ShowWindow(wnd,SW_SHOW);MSG msg;
    while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    return 0;
}
