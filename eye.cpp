#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

using Clock = std::chrono::steady_clock;
static volatile sig_atomic_t stopped = 0;
static void stopHandler(int) { stopped = 1; }
static float clamp(float v, float a=0, float b=1) { return std::clamp(v,a,b); }
static float mix(float a,float b,float t) { return a+(b-a)*t; }
static float smooth(float t) { t=clamp(t); return t*t*(3-2*t); }
static float minimumJerk(float t) { t=clamp(t);return t*t*t*(10+t*(-15+6*t)); }

static std::filesystem::path executablePath() {
#if defined(__APPLE__)
    char probe[1];
    std::uint32_t size=sizeof(probe);
    _NSGetExecutablePath(probe,&size);
    std::vector<char> path(size);
    if(_NSGetExecutablePath(path.data(),&size)!=0)
        throw std::runtime_error("Не удалось найти путь к программе");
    return std::filesystem::canonical(path.data());
#else
    return std::filesystem::canonical("/proc/self/exe");
#endif
}

static bool isAppleTerminal() {
#if defined(__APPLE__)
    const char* program=std::getenv("TERM_PROGRAM");
    return program && std::strcmp(program,"Apple_Terminal")==0;
#else
    return false;
#endif
}

static double defaultFps() {
    // Terminal.app can skip visible frames when its parser is fed faster than it paints.
    return isAppleTerminal()?60:240;
}

static const char* terminalColors(char background) {
    if(isAppleTerminal()) {
        if(!background)return "\x1b[0;39;49m";
        const char* colorTerm=std::getenv("COLORTERM");
        if(!colorTerm || (std::strcmp(colorTerm,"truecolor")!=0 && std::strcmp(colorTerm,"24bit")!=0)) {
            if(background=='b')return "\x1b[0;38;5;255;48;5;16m";
            if(background=='w')return "\x1b[0;38;5;16;48;5;231m";
            if(background=='g')return "\x1b[0;38;5;16;48;5;244m";
        }
    }
    if(background=='b')return "\x1b[0;38;2;235;235;235;48;2;0;0;0m";
    if(background=='w')return "\x1b[0;38;2;0;0;0;48;2;255;255;255m";
    if(background=='g')return "\x1b[0;38;2;0;0;0;48;2;128;128;128m";
    return "\x1b[0;37;49m";
}

struct Image {
    int w=0,h=0;
    std::vector<unsigned char> data;
    explicit Image(const std::filesystem::path& path) {
        std::ifstream f(path,std::ios::binary);
        std::string magic; int max=0;
        f>>magic>>w>>h>>max; f.get();
        if(!f || magic!="P5" || w!=471 || h!=241 || max!=255)
            throw std::runtime_error("Не удалось прочитать assets/eye.pgm");
        data.resize(w*h); f.read(reinterpret_cast<char*>(data.data()),data.size());
        if(!f) throw std::runtime_error("Файл глаза повреждён");
    }
    float sample(float x,float y) const {
        x=clamp(x+8,0,w-1.001f); y=clamp(y-15,0,h-1.001f);
        int ix=int(x),iy=int(y); float fx=x-ix,fy=y-iy;
        return mix(mix(data[iy*w+ix],data[iy*w+ix+1],fx),
                   mix(data[(iy+1)*w+ix],data[(iy+1)*w+ix+1],fx),fy);
    }
};

struct State { float gx=0,gy=0,pupil=22,blink=0; };
static State stateAt(double seconds) {
    float t=std::fmod(std::max(0.0,seconds),24.0);
    struct Key {float t,x,y;};
    static constexpr Key keys[]={
        {0,0,0},{1.3f,0,0},{1.405f,23,-2},{3.8f,23,-2},
        {3.935f,-27,1},{6.2f,-27,1},{6.305f,0,0},{9,0,0},
        {9.105f,19,3},{11.6f,19,3},{11.725f,-22,-3},{14.4f,-22,-3},
        {14.495f,0,0},{17.2f,0,0},{17.31f,26,0},{19.1f,26,0},
        {19.235f,-24,2},{21.5f,-24,2},{21.6f,0,0},{24,0,0}
    };
    State s;
    for(size_t i=1;i<std::size(keys);++i) if(t<=keys[i].t) {
        float u=minimumJerk((t-keys[i-1].t)/(keys[i].t-keys[i-1].t));
        s.gx=mix(keys[i-1].x,keys[i].x,u);
        s.gy=mix(keys[i-1].y,keys[i].y,u); break;
    }
    s.gx+=.22f*std::sin(float(seconds)*2.3f)+.10f*std::sin(float(seconds)*6.7f);
    s.gy+=.16f*std::sin(float(seconds)*1.8f);
    s.pupil=24+7*std::sin(float(seconds)*1.65f)+1.1f*std::sin(float(seconds)*2.9f);
    constexpr float blinks[]={3.10f,7.65f,8.15f,13.25f,18.85f,22.65f};
    for(float start:blinks) {
        float d=t-start;
        if(d>=0 && d<.375f) {
            float b=d<.13f?minimumJerk(d/.13f):
                    d<.155f?1.f:1-minimumJerk((d-.155f)/.22f);
            s.blink=std::max(s.blink,b);
        }
    }
    return s;
}

template<size_t N>
static float interpolate(const std::array<std::array<float,2>,N>& points,float x) {
    if(x<=points.front()[0]) return points.front()[1];
    for(size_t i=1;i<N;++i) if(x<=points[i][0]) {
        float width=points[i][0]-points[i-1][0],t=(x-points[i-1][0])/width;
        size_t a=i>1?i-2:i-1,b=i+1<N?i+1:i;
        float m0=(points[i][1]-points[a][1])/(points[i][0]-points[a][0])*width;
        float m1=(points[b][1]-points[i-1][1])/(points[b][0]-points[i-1][0])*width;
        return (2*t*t*t-3*t*t+1)*points[i-1][1]+(t*t*t-2*t*t+t)*m0+
               (-2*t*t*t+3*t*t)*points[i][1]+(t*t*t-t*t)*m1;
    }
    return points.back()[1];
}
static constexpr std::array<std::array<float,2>,13> upper{{
    {61,198},{80,157},{100,132},{125,111},{150,97},{180,88},{210,88},
    {240,92},{270,101},{300,117},{328,139},{345,158},{355,171}
}};
static constexpr std::array<std::array<float,2>,11> lower{{
    {61,198},{80,204},{110,212},{150,218},{190,220},{230,215},
    {270,207},{310,191},{330,182},{345,176},{355,171}
}};

struct Model {
    const Image& image;
    std::vector<float> skin;
    mutable std::vector<float> lashes;
    mutable float lastBlink=-1,lastLidGaze=1000;
    explicit Model(const Image& source):image(source),skin(471*241),lashes(471*241,255) {
        for(int iy=0;iy<241;++iy)for(int ix=0;ix<471;++ix) {
            float x=ix-8,y=iy+15;
            unsigned hash=unsigned(ix)*374761393u+unsigned(iy)*668265263u;
            hash=(hash^(hash>>13))*1274126177u;
            float grain=float(hash&255)/255-.5f;
            float material=180+57*smooth((x-65)/320)+10*std::sin((y-20)*.018f)+grain*7;
            float bottom=interpolate(lower,x);
            float existing=image.sample(x,y);
            float outside=smooth((y-bottom-4)/20);
            material=mix(material,std::max(existing,material-15),clamp(outside)*.65f);
            float area=smooth((x-55)/35)*(1-smooth((x-402)/40))*
                smooth((y-12-24*(1-smooth((x-90)/90)))/12)*(1-smooth((y-bottom-30)/22));
            skin[iy*471+ix]=mix(image.sample(x,y),material,area);
        }
    }
    static float lid(float x,const State& s,bool upperLid) {
        float u=clamp((x-61)/294),arch=std::sin(u*3.14159265f);
        float opened=upperLid?interpolate(upper,x):interpolate(lower,x);
        float closed=mix(198,171,u)+16*arch;
        opened+=s.gy*(upperLid?.16f:.06f)*arch;
        return mix(opened,closed,s.blink);
    }
    void ink(float x,float y,float radius) const {
        float gx=x+8,gy=y-15;
        int left=std::max(0,int(std::floor(gx-radius-1))),right=std::min(470,int(std::ceil(gx+radius+1)));
        int top=std::max(0,int(std::floor(gy-radius-1))),bottom=std::min(240,int(std::ceil(gy+radius+1)));
        for(int yy=top;yy<=bottom;++yy) {
            float dy=yy+.5f-gy;
            for(int xx=left;xx<=right;++xx) {
                float dx=xx+.5f-gx;
                // These offsets are measured in texture pixels and cannot overflow.
                float coverage=clamp(radius+.65f-std::sqrt(dx*dx+dy*dy));
                lashes[yy*471+xx]=std::min(lashes[yy*471+xx],255-249*coverage);
            }
        }
    }
    void prepare(const State& s) const {
        if(std::abs(s.blink-lastBlink)<.00001f&&std::abs(s.gy-lastLidGaze)<.05f)return;
        lastBlink=s.blink;lastLidGaze=s.gy;
        std::fill(lashes.begin(),lashes.end(),255);
        // The same 65 taper values apply to every hair at every lid position.
        static const auto taper=[] {
            std::array<float,65> values{};
            for(size_t step=0;step<values.size();++step)
                values[step]=std::pow(1-step/64.f,.8f);
            return values;
        }();
        // Both lid margins are independent curves, pinned at the eye corners.
        for(int i=0;i<=300;++i) {
            float x=61+294*i/300.f,u=i/300.f;
            ink(x,lid(x,s,true)-1,1.1f+1.1f*std::sin(u*3.14159265f));
            ink(x,lid(x,s,false)+1,.6f);
        }
        for(int layer=0;layer<2;++layer)for(int cluster=0;cluster<(layer?38:33);++cluster) {
            bool isUpper=layer==0;
            float x=(isUpper?91:89)+cluster*(isUpper?8.05f:7.1f);
            bool clumped=cluster%(isUpper?5:4)!=1;
            int hairs=clumped?(isUpper?6:5):3;
            float rootRadius=isUpper?(clumped?1.65f:1.f):(clumped?1.1f:.75f);
            float spread=(x-(isUpper?190:205))*(isUpper?.29f:.16f);
            float length=isUpper?29+21*std::sin(cluster/32.f*3.14159265f)+5*std::sin(cluster*2.3f):
                                 15+9*std::sin(cluster/37.f*3.14159265f)+2*std::sin(cluster*1.9f);
            float projection=isUpper?-std::cos(s.blink*2.08f):1;
            float dy=length*projection;
            for(int hair=0;hair<hairs;++hair) {
                float offset=(hair-(hairs-1)*.5f)*(isUpper?1.65f:1.1f);
                float rootX=x+offset,rootY=lid(rootX,s,isUpper)+(isUpper?-2:2);
                float dx=spread+offset*(clumped?-.73f:.8f);
                float endY=rootY+dy+(isUpper?1:-1)*std::abs(offset)*.35f;
                float p1x=rootX+dx*.05f,p1y=rootY+dy*.10f;
                float p2x=rootX+dx*1.15f,p2y=rootY+dy*(isUpper?.42f:.88f);
                for(int step=0;step<=64;++step) {
                    float t=step/64.f,u=1-t;
                    float px=u*u*u*rootX+3*u*u*t*p1x+3*u*t*t*p2x+t*t*t*(rootX+dx);
                    float py=u*u*u*rootY+3*u*u*t*p1y+3*u*t*t*p2y+t*t*t*endY;
                    float radius=rootRadius*taper[step]+.08f;
                    ink(px,py,radius);
                }
            }
        }
    }
    float layerSample(const std::vector<float>& layer,float x,float y) const {
        x=clamp(x+8,0,469.999f);y=clamp(y-15,0,239.999f);
        int ix=int(x),iy=int(y);float fx=x-ix,fy=y-iy;
        return mix(mix(layer[iy*471+ix],layer[iy*471+ix+1],fx),
                   mix(layer[(iy+1)*471+ix],layer[(iy+1)*471+ix+1],fx),fy);
    }
    float background(float x,float y) const {
        float ex=clamp(x,-8,462),ey=clamp(y,15,255);
        float distance=std::hypot(x-ex,y-ey);
        float continuation=180+57*smooth((x-65)/320)+10*std::sin((y-20)*.018f)+
            2*std::sin(x*.19f+y*.23f)+1.3f*std::sin(x*.41f-y*.31f);
        return mix(layerSample(skin,ex,ey),continuation,1-std::exp(-distance/65));
    }
    float eye(float x,float y,const State& s) const {
        float original=image.sample(x,y);
        float erasure=smooth((x-120)/45)*(1-smooth((x-312)/32));
        float white=180+72*smooth((x-95)/235)-26*std::pow(std::abs(y-166)/95,1.5f);
        white-=25*(1-smooth((y-interpolate(upper,x))/18));
        white+=1.2f*std::sin(x*.15f+y*.1f);
        float base=mix(original,white,erasure);
        float projectedWidth=62*std::sqrt(1-std::pow(s.gx/105,2));
        float dx=(x-224-s.gx)/projectedWidth,dy=(y-160-s.gy)/56;
        float radius=std::hypot(dx,dy);
        if(radius>1.025f) return base;
        float pupil=s.pupil/62;
        float value=3;
        if(radius>pupil-.015f) {
            // Stretch the iris radially as the pupil dilates; the outer rim stays round.
            float sourceR=.405f+clamp((radius-pupil)/(1-pupil))*.595f;
            float inv=1/std::max(radius,.0001f);
            float texture=image.sample(224+dx*inv*sourceR*62,160+dy*inv*sourceR*56);
            value=mix(3,texture,smooth((radius-pupil+.012f)/.025f));
        }
        float glint=std::hypot((x-212-s.gx*.18f)/2.3f,(y-147-s.gy*.18f)/3.1f);
        value=mix(value,240, .8f*(1-smooth(glint)));
        return mix(base,value,1-smooth((radius-.985f)/.04f));
    }
    float sample(float x,float y,const State& s) const {
        float value=layerSample(skin,x,y);
        if(x>=61&&x<=355) {
            float nt=lid(x,s,true),nb=lid(x,s,false);
            float u=(x-61)/294,arch=std::sin(u*3.14159265f);
            if(y>nt&&y<nb&&nb-nt>.2f) {
                float edge=smooth(std::min(y-nt,nb-y)/1.7f);
                float globe=eye(x,y,s)*mix(.68f,1,smooth((y-nt)/15));
                value=mix(value,globe,edge);
            } else if(y<=nt) {
                // A surface and a fold, not a stretched strip of the photograph.
                float fold=interpolate(upper,x)-19+5*s.blink*arch;
                float crease=std::exp(-std::pow((y-fold)/3.5f,2));
                float margin=std::exp(-std::pow((y-nt)/12,2));
                value-=arch*(18*crease*(1-.3f*s.blink)+28*margin);
                value+=arch*s.blink*12*std::exp(-std::pow((y-(fold+nt)*.5f)/30,2));
            }
        }
        return std::min(value,layerSample(lashes,x,y));
    }
};

struct Frame {
    int w=0,h=0;
    float aspect=.5f;
    bool darkInk=false;
    std::vector<float> xs,ys;
    std::string cells;
    void resize(int width,int height,float cellAspect) {
        w=width; h=height; aspect=cellAspect; cells.assign(w*h,' ');
        xs.resize(w);ys.resize(h);
        float scale=.85f*std::min(float(w-2)/471,float(h)/241/aspect);
        float cw=471*scale,ch=241*scale*aspect;
        for(int x=0;x<w;++x) xs[x]=(x+.5f-(w-cw)*.5f)/scale-8;
        for(int y=0;y<h;++y) ys[y]=(y+.5f-(h-ch)*.5f)/(scale*aspect)+15;
    }
    void draw(const Model& model,const State& s) {
        model.prepare(s);
        static constexpr char ramp[]=" .,:;irsXA253hMHGS#9B&@";
        constexpr int levels=sizeof(ramp)-2;
        for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
            float px=xs[x],py=ys[y];
            bool outside=px< -8 || px>=463 || py<15 || py>=256;
            float value=outside?model.background(px,py):model.sample(px,py,s);
            float tone=clamp(value/255);
            cells[y*w+x]=ramp[int((darkInk?1-tone:tone)*levels+.5f)];
        }
    }
};

static void writeAll(const std::string& text) {
    size_t done=0;
    while(done<text.size()) {
        ssize_t n=::write(STDOUT_FILENO,text.data()+done,text.size()-done);
        if(n<0) {if(errno==EINTR) {if(stopped)return;continue;} throw std::runtime_error("Ошибка вывода в терминал");}
        done+=size_t(n);
    }
}
struct Terminal {
    termios saved{};
    explicit Terminal(char background) {
        if(tcgetattr(STDIN_FILENO,&saved)!=0) throw std::runtime_error("Нужен обычный интерактивный терминал");
        termios raw=saved;raw.c_lflag&=~(ICANON|ECHO);raw.c_iflag&=~(IXON|ICRNL);
        // Poll input without changing file flags shared by the terminal's output.
        raw.c_cc[VMIN]=0;raw.c_cc[VTIME]=0;
        if(tcsetattr(STDIN_FILENO,TCSANOW,&raw)!=0) throw std::runtime_error("Не удалось настроить терминал");
        std::string setup=std::string("\x1b[?1049h\x1b[?25l\x1b[?7l")+terminalColors(background)+"\x1b[2J";
        ::write(STDOUT_FILENO,setup.data(),setup.size());
    }
    ~Terminal() {
        const char* reset="\x1b[?2026l\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l";
        ::write(STDOUT_FILENO,reset,std::strlen(reset));
        tcsetattr(STDIN_FILENO,TCSANOW,&saved);
    }
    std::pair<int,int> size() const {
        winsize ws{};
        if(ioctl(STDOUT_FILENO,TIOCGWINSZ,&ws)==0 && ws.ws_col && ws.ws_row)
            return {ws.ws_col,ws.ws_row};
        return {100,35};
    }
};

struct Options {
    double fps=defaultFps(),time=0,duration=0;
    int w=160,h=50,frames=1000;
    float aspect=.5f;
    bool benchmark=false,snapshot=false,stats=false;
    char background=0;
    std::string render;
};
static Options parse(int argc,char** argv) {
    Options o;
    auto value=[&](int& i){if(++i>=argc)throw std::runtime_error("Не хватает значения параметра");return std::string(argv[i]);};
    for(int i=1;i<argc;++i) {
        std::string a=argv[i];
        if(a=="-b"||a=="-w"||a=="-g")o.background=a[1];
        else if(a=="--fps")o.fps=std::stod(value(i));
        else if(a=="--width")o.w=std::stoi(value(i));
        else if(a=="--height")o.h=std::stoi(value(i));
        else if(a=="--frames")o.frames=std::stoi(value(i));
        else if(a=="--cell-aspect")o.aspect=std::stof(value(i));
        else if(a=="--time")o.time=std::stod(value(i));
        else if(a=="--duration")o.duration=std::stod(value(i));
        else if(a=="--snapshot")o.snapshot=true;
        else if(a=="--benchmark")o.benchmark=true;
        else if(a=="--render")o.render=value(i);
        else if(a=="--stats")o.stats=true;
        else if(a=="--help" || a=="-h") {
            std::cout<<"ASCII-глаз: взгляд, зрачок, моргание\n"
                "Запуск: ashockedeye [-b | -w | -g] [--fps N] [--stats]\n"
                "Фон: без флагов — обычный; -b — чёрный; -w — белый; -g — серый.\n"
                "Пробел — пауза; Q, Esc, Ctrl+C — выход; + / - — FPS.\n"
                "По умолчанию: 240 FPS, в Terminal.app — 60 FPS.\n"
                "--fps 0          Без ограничения FPS\n"
                "--cell-aspect .5 Отношение ширины символа к его высоте\n"
                "--benchmark      Скорость расчёта кадров без вывода в терминал\n"
                "--snapshot --time 1.6  Один текстовый кадр\n"
                "--render out.pgm --time 1.6  Кадр до преобразования в ASCII\n";
            std::exit(0);
        } else throw std::runtime_error("Неизвестный параметр: "+a);
    }
    if(!std::isfinite(o.fps)||o.fps<0||o.fps>10000||o.w<10||o.w>2000||o.h<5||o.h>1000||o.frames<1||o.frames>1000000||
       !std::isfinite(o.aspect)||o.aspect<.1f||o.aspect>2||!std::isfinite(o.time)||o.time<0||!std::isfinite(o.duration)||o.duration<0)
        throw std::runtime_error("Недопустимое значение параметра");
    return o;
}

int main(int argc,char** argv) {
    try {
        Options o=parse(argc,argv);
        auto exe=executablePath();
        Image image(exe.parent_path()/"assets/eye.pgm"); Model model{image};
        if(!o.render.empty()) {
            std::ofstream f(o.render,std::ios::binary);f<<"P5\n471 241\n255\n";
            State s=stateAt(o.time);
            model.prepare(s);
            for(int y=0;y<241;++y)for(int x=0;x<471;++x)f.put(char(clamp(model.sample(x-8,y+15,s),0,255)));
            if(!f)throw std::runtime_error("Не удалось сохранить кадр");
            return 0;
        }
        Frame frame;
        frame.darkInk=o.background=='w'||o.background=='g';
        if(o.snapshot||o.benchmark) {
            frame.resize(o.w,o.h,o.aspect);
            auto start=Clock::now(); unsigned long checksum=0;
            for(int i=0;i<(o.benchmark?o.frames:1);++i) {
                frame.draw(model,stateAt(o.time+i/120.0));
                checksum+=static_cast<unsigned char>(frame.cells[i%frame.cells.size()]);
            }
            if(o.benchmark) {
                double elapsed=std::chrono::duration<double>(Clock::now()-start).count();
                std::cout<<"Render only: "<<o.frames/elapsed<<" FPS; "<<o.w<<"x"<<o.h<<"; "
                         <<elapsed*1000/o.frames<<" ms/frame; checksum "<<checksum<<"\n";
            } else for(int y=0;y<frame.h;++y) std::cout.write(frame.cells.data()+y*frame.w,frame.w)<<'\n';
            return 0;
        }
        if(!isatty(STDIN_FILENO)||!isatty(STDOUT_FILENO))
            throw std::runtime_error("Запусти ashockedeye в терминале; для текстового кадра используй --snapshot");
        std::signal(SIGINT,stopHandler);std::signal(SIGTERM,stopHandler);std::signal(SIGHUP,stopHandler);
        Terminal terminal(o.background);
        std::string previous,output; bool paused=false;
        double animation=0,measured=0; unsigned count=0;
        auto last=Clock::now(),lastStats=last,next=last,started=last;
        while(!stopped) {
            auto now=Clock::now(); double dt=std::chrono::duration<double>(now-last).count();last=now;
            if(!paused)animation+=dt;
            if(o.duration>0&&std::chrono::duration<double>(now-started).count()>=o.duration)break;
            char key;
            while(::read(STDIN_FILENO,&key,1)>0) {
                if(key=='q'||key=='Q'||key==27)stopped=1;
                if(key==' ')paused=!paused;
                if(key=='+'||key=='=')o.fps=o.fps==0?defaultFps():std::min(1000.,o.fps+60);
                if(key=='-')o.fps=o.fps==0?defaultFps():std::max(30.,o.fps-60);
            }
            auto [w,h]=terminal.size();
            if(w<10||h<5) {std::this_thread::sleep_for(std::chrono::milliseconds(50));continue;}
            int drawH=h-(o.stats?1:0);
            bool resized=frame.w!=w||frame.h!=drawH;
            if(resized) {frame.resize(w,drawH,o.aspect);previous.assign(w*drawH,'\0');}
            frame.draw(model,stateAt(animation));
            output="\x1b[?2026h";
            if(resized)output+="\x1b[2J";
            for(int y=0;y<frame.h;++y) {
                int first=0,lastCol=w-1;
                while(first<w&&frame.cells[y*w+first]==previous[y*w+first])++first;
                if(first==w)continue;
                while(lastCol>first&&frame.cells[y*w+lastCol]==previous[y*w+lastCol])--lastCol;
                output+="\x1b["+std::to_string(y+1)+";"+std::to_string(first+1)+"H";
                output.append(frame.cells,y*w+first,lastCol-first+1);
            }
            previous=frame.cells;
            ++count;
            if(std::chrono::duration<double>(now-lastStats).count()>=.5) {
                measured=count/std::chrono::duration<double>(now-lastStats).count();count=0;lastStats=now;
            }
            if(o.stats) {
                std::string label=" FPS "+std::to_string(int(measured+.5))+" | limit "+(o.fps?std::to_string(int(o.fps)):"max")+
                                  " | Space: pause | Q: exit | +/-"+(paused?" | PAUSED":"");
                label.resize(w,' ');output+="\x1b["+std::to_string(h)+";1H"+label;
            }
            output+="\x1b[?2026l";writeAll(output);
            double limit=paused?30:o.fps;
            if(limit>0) {
                next+=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1/limit));
                if(next<Clock::now())next=Clock::now();
                std::this_thread::sleep_until(next);
            } else next=Clock::now();
        }
        return 0;
    } catch(const std::exception& e) {std::cerr<<"Ошибка: "<<e.what()<<'\n';return 1;}
}
