#define main eye_program_main
#include "../eye.cpp"
#undef main
#include <cassert>

int main(int argc,char** argv) {
    assert(argc==2);
    Image image(argv[1]);Model model(image);
    float minP=100,maxP=0;
    int turns=0;float priorDelta=0,priorP=stateAt(0).pupil;
    for(int i=1;i<=2400;++i) {
        float p=stateAt(i/100.0).pupil,delta=p-priorP;
        minP=std::min(minP,p);maxP=std::max(maxP,p);
        if(delta*priorDelta<0)++turns;
        priorP=p;priorDelta=delta;
    }
    assert(minP>=15.8f&&maxP<=32.2f&&minP<18&&maxP>30);
    assert(turns>=10); // Faster variation than the old 8.7-second cycle.
    assert(stateAt(3.1).blink<.001f);
    assert(stateAt(3.245).blink>.999f);
    assert(stateAt(3.45).blink>0);
    assert(stateAt(3.48).blink==0);
    assert(std::abs(stateAt(1.405).gx-23)<.5f);
    State opened{0,0,24,0},closed{0,0,24,1};
    for(float x:{61.f,355.f}) {
        assert(std::abs(Model::lid(x,opened,true)-Model::lid(x,closed,true))<.001f);
        assert(std::abs(Model::lid(x,opened,false)-Model::lid(x,closed,false))<.001f);
    }
    model.prepare(opened);float pupil=model.sample(224,160,opened),brow=model.sample(30,30,opened);
    model.prepare(closed);float covered=model.sample(224,160,closed);
    assert(pupil<10&&covered>150); // The lid covers a pupil that retains its own geometry.
    assert(model.sample(30,30,closed)==brow);
    State other=closed;other.gx=26;other.pupil=16;
    model.prepare(other);assert(std::abs(model.sample(224,160,other)-covered)<.001f);
    std::cout<<"PASS: pupil limits and rate; slower asymmetric blink; rapid gaze; fixed corners; pupil occlusion; stationary surrounding skin.\n";
}
