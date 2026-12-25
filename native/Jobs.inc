void SDNReverb::runJob(int which) {
    if(job.valid()) { status="A job is already running"; return; }
    cancel=false;
    auto p=settings();
    auto controls=mix();
#ifdef APP_API
    auto audio=wave;
    int nc=channels[int(value(FileLayout))];
    int ns=audio?audio->channels:(NInChansConnected()==1?1:2);
    int rate=audio?audio->rate:int(GetSampleRate());
#else
    int ns=NInChansConnected()==1?1:2;
    int nc=NOutChansConnected();
    if(nc!=6 && nc!=8) nc=2;
    int rate=int(GetSampleRate());
#endif
    if(which==2) {
        if(rate<8000 || rate>192000) { status="Set the audio sample rate first"; return; }
        for(int i=0;i<Count;i++) snapshot[i]=value(i);
        status="Calibrating octave decay...";
        calibrating=true;
        job=std::async(std::launch::async,[=]() -> std::string {
            calibration=sdn::calibrate(p,rate,ns,nc,controls,cancel);
            std::ostringstream s;
            s<<"Measured RT60 (s)   "<<std::fixed<<std::setprecision(2);
            for(double v:calibration.measured) {
                if(v>0) s<<v<<"   ";
                else s<<"--   ";
            }
            return s.str();
        });
        return;
    }
#ifdef APP_API
    if(which==1 && !audio) { status="Open a WAV first"; return; }
    WDL_String name,folder;
    GetUI()->PromptForFile(name,folder,which?EFileAction::Save:EFileAction::Open,"wav");
    if(!name.GetLength()) return;
    auto path=std::filesystem::u8path(name.Get());
    if(which==0) {
        status="Loading WAV...";
        job=std::async(std::launch::async,[this,path] {
            auto loaded=std::make_shared<sdn::Wave>(sdn::load(path));
            if(cancel) throw std::runtime_error("Load cancelled");
            std::lock_guard<std::mutex> lock(playback);
            wave=loaded;
            playing=live=false;
            return path.filename().u8string()+"   /   "+std::to_string(wave->rate)+" Hz   /   "+
                   (wave->channels==1?"Mono":"Stereo");
        });
    } else {
        status="Rendering 24-bit WAV...";
        job=std::async(std::launch::async,[=]() -> std::string {
            double v=sdn::render(*audio,path,p,controls,nc,cancel);
            return "Exported "+path.filename().u8string()+"   /   peak "+std::to_string(v)+(v>1?"   /   clipping":"");
        });
    }
#endif
}

void SDNReverb::OnIdle() {
    if(finished.exchange(false) && !job.valid()) status="Playback complete";
    if(job.valid() && job.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
        try {
            status=job.get();
            if(calibrating) {
                bool same=!cancel;
                for(int i=0;i<Count;i++) if(value(i)!=snapshot[i]) same=false;
                if(same) {
                    for(int i=0;i<8;i++) setUI(ScaleBand+i,calibration.spec.scale[i]);
                } else status="Settings changed. Calibration discarded.";
            }
        } catch(const std::exception& e) { status=e.what(); }
        calibrating=false;
    }
    if(auto* g=GetUI()) {
        auto label=[&](int tag,const char* s) {
            if(auto* c=g->GetControlWithTag(tag)) static_cast<ITextControl*>(c)->SetStr(s);
        };
        label(StatusTag,status.c_str());
        float v=peak.exchange(0);
        char s[48];
        snprintf(s,sizeof s,"Peak   %.1f dB",20*log10(std::max(1e-6f,v)));
        label(PeakTag,s);
    }
}
