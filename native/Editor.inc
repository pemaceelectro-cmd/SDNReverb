namespace {
const IColor ink(255,15,24,34),panel(255,31,46,61), paper(255,226,237,246),
             mint(255,107,230,199),muted(255,162,183,203);
class Action final : public IControl {
    std::string title;
    std::function<void()> action;
    bool active=false;
public:
    Action(IRECT b,const char* label,std::function<void()> f):IControl(b),title(label),action(f) {}
    void highlight(bool on) { active=on; SetDirty(false); }
    void Draw(IGraphics& g) override {
        g.FillRoundRect(active?IColor(255,32,79,79):panel,mRECT,5);
        g.DrawText(IText(15,mint),title.c_str(),mRECT);
    }
    void OnMouseDown(float,float,const IMouseMod&) override { action(); }
};

class RoomMap final : public IControl {
    SDNReverb& plugin;
    int drag=-1;
    IRECT bounds;
    float x[3]{},y[3]{};
public:
    RoomMap(IRECT b,SDNReverb& plug):IControl(b),plugin(plug) {}
    void Draw(IGraphics& g) override {
        auto p=plugin.settings();
        auto area=mRECT.GetPadded(-18);
        double scale=std::min(area.W()/p.size[0],area.H()/p.size[1]);
        bounds=area.GetCentredInside(float(scale*p.size[0]),float(scale*p.size[1]));
        g.FillRect(panel,bounds);
        for(int i=1;i<8;i++) {
            float a=bounds.L+i*bounds.W()/8,b=bounds.T+i*bounds.H()/8;
            g.DrawLine(ink,a,bounds.T,a,bounds.B);
            g.DrawLine(ink,bounds.L,b,bounds.R,b);
        }
        g.DrawRect(muted,bounds);
        for(int i=0;i<3;i++) {
            x[i]=bounds.L+float(p.position[i][0]*bounds.W());
            y[i]=bounds.T+float(p.position[i][1]*bounds.H());
        }
        for(int i=0;i<p.count;i++) {
            auto pt=sdn::junction(p.size,i);
            float a=bounds.L+float(scale*pt[0]),b=bounds.T+float(scale*pt[1]);
            for(int j=0;j<2;j++) g.DrawLine(IColor(55,141,178,203),a,b,x[j],y[j]);
            g.FillCircle(mint,a,b,4);
        }
        double angle=p.angle*3.14159265359/180;
        float dx=float(scale*p.width*.5*cos(angle)),dy=float(scale*p.width*.5*sin(angle));
        g.DrawLine(paper,x[2]-dx,y[2]-dy,x[2]+dx,y[2]+dy,nullptr,3);
        g.DrawLine(paper,x[2],y[2],x[2]-float(30*sin(angle)),y[2]+float(30*cos(angle)),nullptr,2);
        for(int i=0;i<3;i++) {
            g.FillCircle(i==0?IColor(255,111,178,255):i==1?IColor(255,255,177,95):paper,x[i],y[i],12);
            g.DrawText(IText(14,ink),i==0?"L":i==1?"R":"M",IRECT(x[i]-12,y[i]-12,x[i]+12,y[i]+12));
        }
    }
    void OnMouseDown(float a,float b,const IMouseMod&) override {
        drag=-1;
        float best=25;
        for(int i=0;i<3;i++) {
            float distance=std::hypot(a-x[i],b-y[i]);
            if(distance<best) { best=distance; drag=i; }
        }
        if(drag>=0) for(int j=0;j<2;j++) plugin.BeginInformHostOfParamChangeFromUI(Position+3*drag+j);
    }
    void OnMouseDrag(float a,float b,float,float,const IMouseMod&) override {
        if(drag<0) return;
        for(int j=0;j<2;j++) {
            int idx=Position+3*drag+j;
            double v=std::clamp(j?(b-bounds.T)/bounds.H():(a-bounds.L)/bounds.W(),0.f,1.f);
            plugin.SendParameterValueFromUI(idx,v);
            plugin.SendParameterValueFromDelegate(idx,v,true);
        }
        SetDirty(false);
    }
    void OnMouseUp(float,float,const IMouseMod&) override {
        if(drag>=0) for(int j=0;j<2;j++) plugin.EndInformHostOfParamChangeFromUI(Position+3*drag+j);
        drag=-1;
    }
};
constexpr const char* tabs[]={"Mix","Space","Network","Walls","Calibration"};
}

void SDNReverb::layout(IGraphics* g) {
    g->AttachPanelBackground(ink);
    g->LoadFont("Roboto-Regular",ROBOTO_FN);
    auto style=DEFAULT_STYLE.WithColor(kFG,panel).WithColor(kFR,muted).WithColor(kX1,mint)
        .WithLabelText(IText(14,paper)).WithValueText(IText(14,mint));
    auto text=[&](IRECT rect,const char* s,int page=-1,int tag=kNoTag) {
        g->AttachControl(new ITextControl(rect,s,IText(15,paper)),tag,page<0?"":tabs[page]);
    };
    auto knob=[&](IRECT rect,int id,int page) {
        g->AttachControl(new IVKnobControl(rect.GetPadded(-4),id,GetParam(id)->GetName(),style,true),kNoTag,tabs[page]);
    };
    auto menu=[&](IRECT rect,int id,int page) {
        g->AttachControl(new IVMenuButtonControl(rect,id,GetParam(id)->GetName(),style),kNoTag,page<0?"":tabs[page]);
    };
    auto show=[g](int page) {
        for(int i=0;i<5;i++) {
            g->ForControlInGroup(tabs[i],[=](IControl* c){ c->Hide(i!=page); });
            static_cast<Action*>(g->GetControlWithTag(800+i))->highlight(i==page);
        }
        g->SetAllControlsDirty();
    };
    g->AttachControl(new ITextControl(IRECT(18,12,242,65),"SDN  REVERB",IText(28,paper)));
    menu(IRECT(285,6,636,67),RoomIndex,-1);
    g->AttachControl(new Action(IRECT(657,21,775,61),"Recall",[this]{loadPreset(int(value(RoomIndex)));}));
    text(IRECT(783,20,950,62),"Peak   --",-1,PeakTag);
    for(int i=0;i<5;i++)
        g->AttachControl(new Action(IRECT(20+i*185,80,200+i*185,119),tabs[i],[show,i]{show(i);}),800+i);
    IRECT body(18,135,942,520);
    for(int i=1;i<=8;i++) knob(body.GetGridCell(i-1,2,4),i,0);
    text(IRECT(20,523,940,550),"Gain trims are relative to the selected room. Spatial dry blends the input with the acoustic direct path.",0);
    g->AttachControl(new RoomMap(IRECT(18,135,475,515),*this),MapTag,tabs[1]);
    text(IRECT(12,515,480,545),"Drag L / R sources and M listener. Positions are in %.",1);
    IRECT grid(482,130,950,550);
    for(int i=0;i<15;i++) {
        int idx=i<3?WidthM+i:i<12?Position+i-3:i==12?Angle:i==13?Spacing:Pattern;
        auto rect=grid.GetGridCell(i,5,3);
        if(idx==Pattern) menu(rect.GetPadded(-6),idx,1);
        else knob(rect,idx,1);
    }
    int ids[]={Decay,Spin,Wander,Nodes,Quality,Stages,Delay1,Delay2,Delay3,Delay4};
    for(int i=0;i<10;i++) {
        auto rect=body.GetGridCell(i,2,5);
        if(i>=3 && i<=5) menu(rect.GetMidVPadded(36).GetPadded(-4),ids[i],2);
        else knob(rect,ids[i],2);
    }
    text(IRECT(10,520,950,548),"Choose 0 to 4 diffusion stages. Delay times apply in order, from left to right.",2);
    for(int i=0;i<8;i++) text(IRECT(110+104*i,127,210+104*i,153),frequencies[i],3);
    for(int row=0;row<6;row++) {
        text(IRECT(6,154+row*65,105,217+row*65),walls[row],3);
        for(int col=0;col<8;col++) {
            IRECT r(110+104*col,154+row*65,210+104*col,217+row*65);
            g->AttachControl(new IVKnobControl(r,Absorb+row*8+col,"",style,true),kNoTag,tabs[3]);
        }
    }
    text(IRECT(0,145,960,178),"Octave decay multipliers   /   63 Hz to 8 kHz",4);
    for(int i=0;i<8;i++) knob(IRECT(18,185,942,360).GetGridCell(i,1,8),ScaleBand+i,4);
    text(IRECT(15,370,945,405),"Measure the wet impulse and fit the decay of each octave to the room target. This may take several minutes.",4);
    g->AttachControl(new Action(IRECT(290,430,520,476),"Calibrate RT60",[this]{runJob(2);}),kNoTag,tabs[4]);
    g->AttachControl(new Action(IRECT(540,430,670,476),"Cancel",[this]{cancel=true;}),kNoTag,tabs[4]);
#ifdef APP_API
    const char* actions[]={"Open WAV","Play","Stop","Export 24-bit","Cancel job","Live input"};
    for(int i=0;i<6;i++) g->AttachControl(new Action(IRECT(20+i*122,560,137+i*122,599),actions[i],[this,i] {
        if(i==0 || i==3) runJob(i==0?0:1);
        else if(i==4) cancel=true;
        else {
            std::lock_guard<std::mutex> lock(playback);
            live=i==5;
            playing=i==1 && wave!=nullptr;
            restart=true; cursor=0;
            status=live?"Monitoring live input":playing?"Playing WAV":i==1?"Open a WAV first":"Stopped";
        }
    }));
    menu(IRECT(760,548,940,603),FileLayout,-1);
#endif
    text(IRECT(10,603,950,639),status.c_str(),-1,StatusTag);
    show(0);
}
