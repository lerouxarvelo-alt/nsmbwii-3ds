#include "libretro.h"
#include <algorithm>
#include <cstdint>
#include <cstdarg>
#include <cstring>
#include <cstdio>
#include <ctime>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <iostream>
#include <filesystem>
#include <chrono>
#include <map>
#include <dlfcn.h>
#include <list>
#include <memory>
#include <stdexcept>
using namespace std;
string profile; FILE *vf=nullptr,*af=nullptr;
vector<unsigned> screen;
unsigned w,h,frames,buttons;
bool sampled=false, takeFrame=true;
static string label(istringstream &in){
    string s;
    if(!(in>>s)||s.size()>100||s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=string::npos)
        throw runtime_error("Invalid profile-local snapshot name");
    return s;
}
#include "vk_front.hpp"
FILE *logfile;
static int mx=0,my=0; static bool pointerDown;
map<string, string> settings;
static void logmsg(enum retro_log_level l,const char* fmt,...){
    if(l<RETRO_LOG_INFO || ftell(logfile)>3000000) return;
    va_list args;va_start(args,fmt);vfprintf(logfile,fmt,args);va_end(args);fflush(logfile);
}
bool env(unsigned cmd,void *data) {
    if(vkt::handle(cmd,data))return true;
    switch (cmd) {
        case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
            *(const char**)data=profile.c_str(); return true;
        case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((retro_log_callback*)data)->log=logmsg;return true;
        case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:*(unsigned*)data=2;return true;
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:{
            for(auto* opt=((retro_core_options_v2*)data)->definitions; opt->key; opt++){
                if(opt->default_value) settings[opt->key]=opt->default_value;
            }return true;
        }
        case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS: case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
        case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:case RETRO_ENVIRONMENT_SET_GEOMETRY: return true;
        case RETRO_ENVIRONMENT_SET_MEMORY_MAPS: {
            auto* maps=(retro_memory_map*)data;
            for(unsigned i=0;i<maps->num_descriptors;++i) fprintf(logfile,"Map %zx length %zx\n",maps->descriptors[i].start,maps->descriptors[i].len);
            return true;
        }
        case RETRO_ENVIRONMENT_GET_VARIABLE:{
            auto* var=(retro_variable*)data;
            string name=var->key;
            if(name=="citra_is_new_3ds"){fprintf(stderr,"Old 3DS mode set, default was %s\n",settings[name].c_str());var->value="Old 3DS";return true;}
            if(name.find("graphics_api")!=string::npos){var->value="Vulkan";return true;}
            if(name.find("enable_touch_touchscreen")!=string::npos){var->value="enabled";return true;}
            if(name.find("region_value")!=string::npos){var->value="USA";return true;}
            if(!settings.count(name)) return false;
            var->value=settings[name].c_str();return true;
        }
        case RETRO_ENVIRONMENT_SET_MESSAGE: cerr<<"Message: "<<((retro_message*)data)->msg<<"\n";if(strstr(((retro_message*)data)->msg,"Fatal Error")) _Exit(5);return true;
        case RETRO_ENVIRONMENT_SHUTDOWN:cerr<<"request shutdown\n";exit(2);
        default: return false;
    }
}
void video(const void*d,unsigned width,unsigned height,size_t pitch) {
    if(!d||!width||!height)return;
    if(d==(void*)-1){vkt::read(width,height,!sampled || takeFrame || vf);return;}
    w=width;h=height;screen.resize(w*h);
    for(unsigned row=0;row<h;++row)memcpy(&screen[row*w],(char*)d+row*pitch,w*4);
}
void recordframe() {
    if(vf && w && h) fwrite(screen.data(),sizeof(unsigned),w*h,vf);
}
void snapshot(string dest) {
    if(!w)return;
    ofstream fp(dest+".ppm",ios::binary);fp<<"P6\n"<<w<<" "<<h<<"\n255\n";
    vector<char> pixels(screen.size()*3);
    auto out=pixels.data();
    for(auto v:screen){*out++=v>>16;*out++=v>>8;*out++=v;}
    if(!fp.write(pixels.data(),pixels.size()))throw runtime_error("Snapshot write failed");
}
unsigned keys(string str){
    unsigned bits=0;const string list="BYsSUDLRAXqrzt";
    for(char c:str){auto i=list.find(c);if(i!=string::npos)bits|=1u<<i;}
    return bits;
}
// Only this process can restore a RAM bookmark. Never carry live code
// across builds or restore a branch after its campaign journal changed.
struct Bookmark {
    vector<char> core, journal;
    int mx=0,my=0;
    unsigned buttons=0;
};
class History {
    static constexpr unsigned capacity=6;
    map<string,Bookmark> slots;
    list<string> lru;
    static vector<char> journal(){
        const auto path=profile+"/azahar/sdmc/NSMB2-WiiSave.dat";
        if(!filesystem::exists(path))return {};
        if(filesystem::file_size(path)>65536)throw runtime_error("Unexpected save length");
        ifstream file(path,ios::binary);
        vector<char> raw(filesystem::file_size(path));
        if(!file.read(raw.data(),raw.size()))throw runtime_error("Could not inspect journal");
        return raw;
    }
    void touch(const string &key){lru.remove(key);lru.push_back(key);}
public:
    void remember(const string &key){
        Bookmark next;
        next.core.resize(retro_serialize_size());
        if(next.core.empty() || !retro_serialize(next.core.data(),next.core.size()))
            throw runtime_error("Checkpoint rejected");
        next.mx=mx;next.my=my;next.buttons=buttons;next.journal=journal();
        slots[key]=std::move(next);touch(key);
        if(lru.size()>capacity){
            cout<<"evicted "<<lru.front()<<endl;
            slots.erase(lru.front());lru.pop_front();
        }
        cout<<"remember 1 "<<key<<" "<<slots[key].core.size()<<endl;
    }
    void recall(const string &key){
        if(!slots.count(key))throw runtime_error("Unknown bookmark");
        auto &m=slots.at(key);
        if(m.journal!=journal())throw runtime_error("SD journal changed since bookmark");
        if(!retro_unserialize(m.core.data(),m.core.size()))throw runtime_error("Restore failed");
        mx=m.mx;my=m.my;buttons=m.buttons;pointerDown=false;
        touch(key);
        cout<<"recall 1 "<<key<<endl;
    }
};

int main(int argc,char**argv){
    History history;
    if(argc<3)return 1;
    sampled=argc==4 && string(argv[3])=="--sampled";
    if(argc>3 && !sampled)return 1;
    profile=filesystem::absolute(argv[1]).string();
    filesystem::create_directories(profile);
    logfile=fopen((profile+"/trace.log").c_str(),"w");
    retro_set_environment(env);
    retro_set_video_refresh(video);
    retro_set_input_poll([]{});
    retro_set_input_state([](unsigned port,unsigned device,unsigned idx,unsigned id)->int16_t{
        if(device==RETRO_DEVICE_POINTER){
            if(id==RETRO_DEVICE_ID_POINTER_X)return (mx+40)*65534/400-32767;
            if(id==RETRO_DEVICE_ID_POINTER_Y)return (my+240)*65534/480-32767;
            if(id==RETRO_DEVICE_ID_POINTER_PRESSED)return pointerDown;
        }
        return !port && device==RETRO_DEVICE_JOYPAD && id<16 && ((buttons>>id)&1);
    });
    retro_set_audio_sample([](int16_t a,int16_t b){if(af){fwrite(&a,2,1,af);fwrite(&b,2,1,af);}});
    retro_set_audio_sample_batch([](const int16_t*b,size_t n){if(af)fwrite(b,4,n,af);return n;});
    retro_init();
    string rom=filesystem::absolute(argv[2]).string();
    retro_game_info info{rom.c_str(),nullptr,0,nullptr};
    if(!retro_load_game(&info)){cerr<<"Load failed\n";return 2;}
    vkt::init(); retro_system_av_info av{};retro_get_system_av_info(&av);cout<<av.timing.fps<<" fps, "<<av.timing.sample_rate<<" Hz"<<endl;cout<<"Started\n"<<flush;
    for(string str;getline(cin,str);) {
        istringstream in(str);string command;
        auto begin=chrono::steady_clock::now();
        while(in>>command){
            if(command=="begin"){string part=label(in);
                if(vf||af)throw runtime_error("Already recording");
                vf=fopen((profile+"/"+part+".bgr0").c_str(),"wb");
                af=fopen((profile+"/"+part+".pcm").c_str(),"wb");
                if(!vf||!af)throw runtime_error("Could not start recording");
                cout<<"clip "<<part<<" starts at "<<frames<<endl;
                continue;}
            if(command=="end"){if(!vf||!af)throw runtime_error("Missing recording");fclose(vf);fclose(af);vf=af=nullptr;cout<<"stop "<<frames<<endl;continue;}
            if(command=="quit"){retro_unload_game();vkt::close();retro_deinit();return 0;}
            if(command=="remember"){history.remember(label(in));continue;}
            if(command=="recall"){history.recall(label(in));continue;}
            if(command=="save"||command=="load"){
                string slot=label(in);string file=profile+"/"+slot+".sav";
                if(command=="save"){
                    vector<char> buf(retro_serialize_size()); bool ok=retro_serialize(buf.data(),buf.size());
                    if(!ok||!ofstream(file,ios::binary).write(buf.data(),buf.size()))throw runtime_error("Save failed");
                    cout<<"save "<<ok<<" "<<buf.size()<<endl;
                }else if(filesystem::exists(file)){
                    vector<char> buf(filesystem::file_size(file));ifstream(file,ios::binary).read(buf.data(),buf.size());
                    if(!retro_unserialize(buf.data(),buf.size()))throw runtime_error("Load failed");
                    cout<<"load 1"<<endl;
                }else throw runtime_error("Missing checkpoint");
                continue;
            }
            if(command=="pic"){snapshot(profile+"/"+label(in));continue;}
            if(command=="tap"){
                takeFrame=true; in>>mx>>my;
                buttons=0;pointerDown=true;
                for(int i=0;i<5;++i){retro_run(); recordframe();++frames;}
                pointerDown=false;
                for(int i=0;i<4;++i){retro_run(); recordframe();++frames;}
                continue;
            }
            int n=atoi(command.c_str());
            buttons=keys(command.substr(command.find_first_not_of("0123456789")==string::npos?command.size():command.find_first_not_of("0123456789")));
            for(int i=0;i<n;++i){
                takeFrame = (i+1 == n);
                retro_run(); recordframe();
                ++frames;
                if(frames%120==0)cout<<"Frame "<<frames<<endl;
            }
        }
        snapshot(profile+"/now");
        cout<<"READY "<<frames<<" "<<w<<"x"<<h<<" "<<chrono::duration<double>(chrono::steady_clock::now()-begin).count()<<"s"<<endl;
    }
    retro_unload_game();vkt::close();retro_deinit();
}
