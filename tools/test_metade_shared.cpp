// Algebraic/edge-case tests of the adapted operators; no CED experiment.
#define main metade_solver_main
#include "../standalone_ced/metade.cpp"
#undef main
#include <cassert>
int main() {
    Schedule current(std::vector<double>(32,.8));
    std::vector<double> out(32),again(32);
    std::array<Schedule,8> archive;
    std::array<double,8> fitness;
    for(int i=0;i<8;++i) {archive[i]=Schedule(std::vector<double>(32,.1+.05*i));fitness[i]=i;}
    // Bin crossover at CR=0 must still change exactly one forced coordinate.
    Params p{{0,0,1,1,4,0}};
    executor_trial(p,current,archive,fitness,10,123,out);
    assert(std::count(out.begin(),out.end(),.1)==1);
    assert(std::count(out.begin(),out.end(),.8)==31);
    // Literal author's exp rule at CR=1 produces length zero.
    p[1]=1;p[5]=1;
    executor_trial(p,current,archive,fitness,10,123,out);
    assert(std::equal(out.begin(),out.end(),current.data()));
    // Arithmetic crossover CR=1 and F=0 returns the primary best vector.
    p[5]=2;
    executor_trial(p,current,archive,fitness,10,123,out);
    for(size_t j=0;j<out.size();++j) assert(std::abs(out[j]-archive[0][j])<1e-14);
    for(int a=0;a<4;++a) for(int b=0;b<4;++b) for(int k=1;k<=4;++k) for(int c=0;c<3;++c) {
        current=archive[3];
        p={{.6,.45,double(a),double(b),double(k),double(c)}};
        executor_trial(p,current,archive,fitness,10,7654,out);
        executor_trial(p,current,archive,fitness,10,7654,again);
        assert(out==again);
        for(double x:out) assert(std::isfinite(x)&&x>=0&&x<=1);
    }
    std::cout<<"PASS MetaDE forced crossover, source exp edge, arithmetic identity, all 192 strategy combinations and paired determinism\n";
}
