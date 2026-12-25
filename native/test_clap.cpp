#define NOMINMAX
#include <windows.h>
#include <clap/clap.h>
#include <cmath>
#include <iostream>

int main(int argc,char** argv) {
    if(argc!=2) return 1;
    auto module=LoadLibraryA(argv[1]);
    if(!module) return 2;
    auto entry=(const clap_plugin_entry_t*)GetProcAddress(module,"clap_entry");
    if(!entry || !entry->init(argv[1])) return 3;
    auto factory=(const clap_plugin_factory_t*)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
    clap_host_t host{CLAP_VERSION,nullptr,"SDN Test","SDN","","1",
        [](const clap_host_t*,const char*)->const void*{ return nullptr; },
        [](const clap_host_t*){},[](const clap_host_t*){},[](const clap_host_t*){}};
    auto plug=factory->create_plugin(factory,&host,factory->get_plugin_descriptor(factory,0)->id);
    if(!plug || !plug->init(plug)) return 4;
    auto gui=(const clap_plugin_gui_t*)plug->get_extension(plug,CLAP_EXT_GUI);
    uint32_t width=0,height=0;
    if(!gui || !gui->create(plug,CLAP_WINDOW_API_WIN32,false) ||
       !gui->get_size(plug,&width,&height) || !width || !height) return 12;
    std::cout<<"Editor "<<width<<" x "<<height<<std::endl;
    HWND parent=CreateWindowExW(0,L"STATIC",L"SDN editor test",WS_POPUP,
                                0,0,width,height,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    clap_window_t window{};
    window.api=CLAP_WINDOW_API_WIN32;
    window.win32=parent;
    if(!parent || !gui->set_parent(plug,&window) || !GetWindow(parent,GW_CHILD)) return 13;
    gui->destroy(plug);
    DestroyWindow(parent);
    auto ports=(const clap_plugin_audio_ports_config_t*)plug->get_extension(plug,CLAP_EXT_AUDIO_PORTS_CONFIG);
    if(!ports || ports->count(plug)!=6) return 5;
    for(unsigned i=0;i<6;i++) {
        clap_audio_ports_config_t cfg{};
        if(!ports->get(plug,i,&cfg) || !ports->select(plug,cfg.id)) return 6;
        unsigned ni=cfg.main_input_channel_count,no=cfg.main_output_channel_count;
        std::cout<<ni<<" -> "<<no<<std::endl;
        if(!plug->activate(plug,44100,1,128) || !plug->start_processing(plug)) return 7;
        float x[2][128]{},y[8][128]{},*in[]={x[0],x[1]},*out[8];
        double energy[8]{};
        for(int c=0;c<8;c++) out[c]=y[c];
        clap_audio_buffer_t a{in,nullptr,ni},b{out,nullptr,no};
        clap_process_t q{};
        clap_input_events_t inputs{nullptr,[](const clap_input_events_t*)->uint32_t{return 0;},
            [](const clap_input_events_t*,uint32_t)->const clap_event_header_t*{return nullptr;}};
        clap_output_events_t outputs{nullptr,[](const clap_output_events_t*,const clap_event_header_t*){return true;}};
        q.in_events=&inputs; q.out_events=&outputs;
        q.frames_count=128; q.audio_inputs=&a; q.audio_outputs=&b;
        q.audio_inputs_count=q.audio_outputs_count=1;
        x[0][0]=1;
        for(int block=0;block<96;block++) {
            q.steady_time=block*128;
            if(plug->process(plug,&q)==CLAP_PROCESS_ERROR) return 8;
            x[0][0]=0;
            for(unsigned c=0;c<no;c++) for(auto v:y[c]) energy[c]+=v*v;
        }
        for(unsigned c=0;c<no;c++)
            if(!std::isfinite(energy[c]) || (c==3?energy[c]!=0:energy[c]<=0)) return 9;
        plug->stop_processing(plug);
        plug->deactivate(plug);
    }
    plug->destroy(plug);
    entry->deinit();
    FreeLibrary(module);
    return 0;
}
