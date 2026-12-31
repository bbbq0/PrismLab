void tests(Path out){
    fs::create_directories(out);
    ofstream log(out/"checks.txt");
    auto verify=[&](string name,double value,double ref,double tol){
        log<<setprecision(13)<<name<<" = "<<value<<" expected "<<ref<<" tolerance "<<tol<<endl;
        check(isfinite(value)&&abs(value-ref)<=tol,"Test failed: "+name);
    };
    verify("BK7 d line",glass(1,588).n,1.51680,.00004);
    verify("SF11 d line",glass(2,588).n,1.78472,.0001);
    verify("SF11 blue transmission",exp(-25*glass(2,400).mu),.6,1e-12);
    verify("photopic peak",cie[555].y,1,1e-9);
    verify("sRGB round trip",(linearRGB(XYZ({.35,.9,.4}))-V{.35,.9,.4}).len(),0,1e-6);
    Ray r{{},X,Y,{}};
    auto b=bend(r,X*(-1),1/1.5,1);
    verify("normal reflectance",b.r.power.i,.04,1e-12);
    verify("normal transmittance",b.t.power.i,.96,1e-12);
    r.d=dir(30);r.axis=Z;b=bend(r,X*(-1),1/1.5,1);
    verify("Snell",b.t.d.y,1./3,1e-12);
    r.d=dir(50);b=bend(r,X*(-1),1.5,-1);
    verify("TIR",b.r.power.i,1,1e-12);
    r.power.u=1;
    auto pol=bend(r,X*(-1),1.5,-1).r.power;
    verify("TIR retains polarization",hypot(pol.u,pol.v),1,1e-12);
    check(abs(pol.v)>.1,"Missing TIR phase shift");r.power.u=0;
    r.power.q=-1;r.d=dir(atan(1.5)/rad);
    verify("Brewster p",bend(r,X*(-1),1/1.5,0).r.power.i,0,1e-14);
    Scene s;s.air=.001;s.lamps={{{0,0,40},{0,90,0},0,0,0,0,555,1}};
    Grid g(51,51);auto e=simulate(s,g,1,1);
    verify("air attenuation",e.detected,exp(-.04),1e-12);
    verify("normalized lux",683*g.a[25*51+25].y,683*exp(-.04),1e-10);
    s.air=0;
    Optic slab;slab.kind=Box;slab.center={0,0,20};slab.size={50,50,10};s.parts={slab};s.prepare();
    e=simulate(s,g,1,1);auto bk=glass(1,555);
    double R=pow((bk.n-1)/(bk.n+1),2),a=exp(-10*bk.mu);
    verify("plate incl. ghosts",e.detected,(1-R)*(1-R)*a/(1-R*R*a*a),1e-6);
    verify("plate balance",e.error(),0,1e-12);
    s.parts[0].center.z=5.0001;s.prepare();validateScene(s);
    verify("plate just above detector",simulate(s,g,1,1).detected,e.detected,1e-12);
    auto reject=[&](Scene t,string title){
        t.prepare();bool invalid=false;
        try{validateScene(t);}catch(const runtime_error&){invalid=true;}
        verify(title,invalid?1:0,1,0);
    };
    s.parts[0].center.z=5;reject(s,"reject coincident bottom");
    s.parts[0].center.z=20;s.parts.push_back(slab);reject(s,"reject glass overlap");
    s.parts.pop_back();s.lamps[0].p.z=20;reject(s,"reject embedded source");
    s.mode=2;s.lamps[0].p.x=50;s.parts[0].angles.y=1;reject(s,"reject tilted 2D");
    for(int mat:{1,2,3}){
        Scene t;station(t,{10,20,15,45,37},mat);t.prepare();
        Grid f(120,90);e=simulate(t,f,60,5);
        verify("steering power "+to_string(mat),e.error(),0,1e-10);
        check(e.detected>1.8,"Missing redirected beams");
        if(mat==3)verify("mirror throughput",e.detected,.94*3,1e-10);
    }
    Scene d=demo(0);
    for(int nm:{460,650}){
        double n=glass(2,nm).n,inc=asin(.5*n)/rad;
        d.parts.resize(1);d.parts[0].angles.x=30-inc;d.prepare();
        d.lamps[0].nm=nm;d.lamps[0].width=0;
        V strongest;double top=0;
        Engine tr{d,g,[&](V start,V end,V c,double){
            if(start.x> -118&&c.len()>top){top=c.len();strongest=(end-start).unit();}
        }};
        tr.lamp(d.lamps[0],1);
        verify("minimum deviation "+to_string(nm),-atan2(strongest.y,strongest.x)/rad,2*inc-60,.0001);
    }
    Scene fast=demo(1),reference=fast;reference.tree.clear();
    Grid ga(100,90),gb(100,90);
    auto e1=simulate(fast,ga,35,10),e2=simulate(reference,gb,35,10);
    verify("accelerated flux",e1.detected,e2.detected,1e-12);
    verify("accelerated image",difference(ga,gb,1),0,1e-10);
    for(int i=0;i<360;i+=3){orbit(fast,i);validateScene(fast);}
    verify("dark target",solve(Grid(12,8),6,false,1).error,0,0);
    // Test fractional input coverage: reduce three source pixels to two.
    png(out/"resample.png",3,1,{0xffffffffu,0xff000000u,0x00ffffffu});
    Grid down=readImage(out/"resample.png",2);
    verify("area-weighted reduction",down.a[0].y,2./3.,1e-6);
    verify("transparent over black",down.a[1].y,0,1e-12);
    for(int j=0;j<3;j++){
        Scene t=demo(j);Grid temp(200,150);
        auto en=simulate(t,temp,100,5);
        verify("demo balance "+to_string(j),en.error(),0,1e-9);
        if(j)check(en.detected>0,"No tabletop illumination");
        if(j)verify("detector flux "+to_string(j),accumulate(temp.flux.begin(),temp.flux.end(),0.),en.detected,1e-10);
        render(t,out/("preset"+to_string(j)),j==1?2800:800,2,720);
    }
    // Independent raster targets drawn with integer masks. No ray data in these inputs.
    Grid sun(96,72),star(96,72);
    for(int y=0;y<72;y++)for(int x=0;x<96;x++){
        double u=x-47.5,v=y-34.5,t=y/72.;
        if(u*u+v*v<27*27&&(y<33||y%6<4))
            sun.a[y*96+x]=XYZ({1-t*.35,pow(1-t,4),.02+pow(t,3)});
        if(y==65&&abs(u)<36)sun.a[y*96+x]=XYZ({.05,.4,1});
        for(int k=0;k<6;k++){
            V q=dir(60.*k+15),p{u,v,0};
            if(dot(p,q)>6&&dot(p,q)<33&&abs(dot(p,cross(Z,q)))<2)
                star.a[y*96+x]=XYZ(k%2?V{.05,.56,1}:V{1,.22,.01});
        }
    }
    png(out/"sun.png",96,72,rgb(sun,1));png(out/"star.png",96,72,rgb(star,1));
    auto score=design(readImage(out/"sun.png",96),out/"sun",108,false,1);
    log<<"sun relative error "<<score<<endl;check(score<.22,"Sun fit");
    score=design(readImage(out/"star.png",96),out/"star",12,true,1);
    log<<"star relative error "<<score<<endl;check(score<.48,"Star fit");
    steerTest(out/"rail");
    log<<"rail steering and centroid checks passed\nPASS\n";
}
