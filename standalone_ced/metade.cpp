/* MetaDE: disclosed shared-population CED adaptation, NOT unmodified MetaDE.
 * MetaDE: Chen/Feng/Cheng, DOI 10.1109/TEVC.2025.3541587.
 * Derived mutation/crossover equations from EMI-Group/metade (GPL-3.0).
 * See reproduction_2026/MetaDE_LICENSE and ../docs/METADE_PROTOCOL.md.
 * Eight shared schedule individuals; one updated by each MPI rank.
 * A distributed eight-member SIX-DIMENSIONAL parameter DE competes online.
 * Each parameter comparison costs TWO exact schedule evaluations, with the
 * same reference snapshot and common random seed. No offline training.
 */
#include "benchmark_config.h"
#include "ced_problem.h"
#include "mpi_support.h"
#include <array>
#include <numeric>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
#include <memory>
#include <cstring>

namespace sc = standalone_ced;
namespace {
using Params = std::array<double,6>;
// Immutable schedule view. Initial references share an MPI window; identical
// later archive entries share owned storage. Slots, values and RNG are unchanged.
struct Schedule {
    std::shared_ptr<const std::vector<double>> owner;
    const double* pointer=nullptr;
    size_t length=0;
    Schedule()=default;
    Schedule(const double* p,size_t n):pointer(p),length(n) {}
    explicit Schedule(const std::vector<double>& x)
        :owner(std::make_shared<const std::vector<double>>(x)),pointer(owner->data()),length(owner->size()) {}
    const double* data() const {return pointer;}
    size_t size() const {return length;}
    double operator[](size_t i) const {return pointer[i];}
};
const Params lower{{0,0,0,0,1,0}};
const Params upper{{1,1,4-1e-5,4-1e-5,5-1e-5,3-1e-5}};
double uniform(std::mt19937_64& rng) { return std::generate_canonical<double,53>(rng); }
double clip(double x,double lo=0,double hi=1) { return std::min(hi,std::max(lo,x)); }

Params outer_trial(const std::array<Params,8>& population,int rank,std::mt19937_64& rng) {
    std::array<int,8> order; std::iota(order.begin(),order.end(),0);
    std::shuffle(order.begin(),order.end(),rng);
    // Literal source DE replacement rule; retains possible duplicate last index.
    for (int& i:order) if(i==rank) i=7;
    int forced=std::uniform_int_distribution<int>(0,5)(rng);
    Params result=population[rank];
    for(int d=0;d<6;++d) {
        bool cross=uniform(rng)<.9;
        if(cross||d==forced)
            result[d]=clip(population[order[0]][d]+.5*(population[order[1]][d]-population[order[2]][d]),lower[d],upper[d]);
    }
    return result;
}

void executor_trial(const Params& p,const Schedule& current,
                    const std::array<Schedule,8>& archive,
                    const std::array<double,8>& archive_fitness,double current_fitness,
                    uint64_t key,std::vector<double>& result) {
    std::mt19937_64 rng(key);
    std::array<const Schedule*,9> refs;
    refs[0]=&current;
    int best=0; double best_y=current_fitness;
    for(int i=0;i<8;++i) {
        refs[i+1]=&archive[i];
        if(archive_fitness[i]<best_y) {best=i+1;best_y=archive_fitness[i];}
    }
    std::array<int,9> choice; std::iota(choice.begin(),choice.end(),0);
    std::shuffle(choice.begin(),choice.end(),rng);
    // Preserve upstream de_diff_sum: current index 0 is replaced by last index.
    for(int& i:choice) if(i==0) i=8;
    // pbest pool=floor(9*.05), clamped to one: pbest equals best.
    std::array<int,4> bases{{choice[0],best,best,0}};
    int primary=bases[static_cast<int>(std::floor(p[2]))];
    int secondary=bases[static_cast<int>(std::floor(p[3]))];
    int differences=static_cast<int>(std::floor(p[4]));
    int crossover=static_cast<int>(std::floor(p[5]));
    int dimension=static_cast<int>(current.size());
    int start=std::uniform_int_distribution<int>(0,dimension-1)(rng);
    int length=0;
    if(crossover==1) {
        // Original JAX exponential rule: min(geometric(CR),D)-1.
        // p=0 is handled by its limiting length D-1; p=1 gives zero.
        if(p[1]<=0) length=dimension-1;
        else if(p[1]<1) {
            double failures=std::floor(std::log1p(-uniform(rng))/std::log1p(-p[1]));
            length=static_cast<int>(std::min<double>(dimension-1,failures));
        }
    }
    for(int j=0;j<dimension;++j) {
        double difference=0;
        for(int k=0;k<differences;++k)
            difference+=(*refs[choice[1+2*k]])[j]-(*refs[choice[2+2*k]])[j];
        double mutation=(*refs[primary])[j]+p[0]*((*refs[secondary])[j]-(*refs[primary])[j])+p[0]*difference;
        double value=current[j];
        if(crossover==0) {
            bool cross=uniform(rng)<p[1];
            if(cross||j==start) value=mutation;
        } else if(crossover==1) {
            if((j-start+dimension)%dimension<length) value=mutation;
        } else value=current[j]+p[1]*(mutation-current[j]);
        result[j]=clip(value);
    }
}

}

int main(int argc,char** argv) {
    sc::MpiSession mpi(&argc,&argv);
    try {
        sc::require_eight_processes(mpi.size());
        unsigned seed=20260616;
        if(argc==3 && std::string(argv[1])=="--seed") seed=static_cast<unsigned>(std::stoul(argv[2]));
        else if(argc!=1) throw std::invalid_argument("Usage: executable [--seed 20260616..20260625]");
        if(seed<20260616||seed>20260625||std::getenv("CED_SEED")) throw std::invalid_argument("Invalid seed configuration");
        static_assert(MAXGEN==50 && sc::kPopulationSize==8,"Requires population 8 and 50 generations");
        const int rank=mpi.rank();
        sc::CedProblem problem(sc::kCloudCount,sc::kEdgeCount,sc::kDeviceCount,TNUM,MOPT_NUM,sc::kDataPath,sc::kPowerPath);
        const int dimension=problem.dimension();
        std::mt19937_64 rng(static_cast<uint64_t>(seed)+static_cast<uint64_t>(rank)*130363U);
        std::vector<double> local(dimension),incumbent_trial(dimension),challenger_trial(dimension);
        for(double& x:local) x=uniform(rng);
        sc::SharedDoubleBuffer population(static_cast<size_t>(8)*dimension);
        std::memcpy(population.data()+static_cast<size_t>(rank)*dimension,local.data(),sizeof(double)*dimension);
        population.synchronize();
        std::array<Schedule,8> references;
        for(int r=0;r<8;++r) references[r]=Schedule(population.data()+static_cast<size_t>(r)*dimension,dimension);
        double local_y=problem.evaluate(local);
        std::array<double,8> values;
        MPI_Allgather(&local_y,1,MPI_DOUBLE,values.data(),1,MPI_DOUBLE,MPI_COMM_WORLD);
        Params parameters;
        for(int j=0;j<6;++j) parameters[j]=lower[j]+uniform(rng)*(upper[j]-lower[j]);
        std::array<Params,8> all_parameters;
        std::array<double,MAXGEN+1> history;
        history[0]=*std::min_element(values.begin(),values.end());
        int parameter_accepts=0;
        MPI_Barrier(MPI_COMM_WORLD);
        double start_time=sc::wall_time();
        for(int generation=1;generation<=MAXGEN;++generation) {
            MPI_Allgather(parameters.data(),6,MPI_DOUBLE,all_parameters.data(),6,MPI_DOUBLE,MPI_COMM_WORLD);
            Params challenger=outer_trial(all_parameters,rank,rng);
            uint64_t pair_key=rng();
            // Nine input slots refer to EIGHT distinct population individuals:
            // slot zero aliases this rank's member. No ninth individual/archive.
            const Schedule current=references[rank];
            executor_trial(parameters,current,references,values,local_y,pair_key,incumbent_trial);
            executor_trial(challenger,current,references,values,local_y,pair_key,challenger_trial);
            double incumbent_y=problem.evaluate(incumbent_trial);
            double challenger_y=problem.evaluate(challenger_trial);
            const bool challenger_wins=challenger_y<incumbent_y;
            if(challenger_wins) {parameters=challenger;++parameter_accepts;}
            const double candidate_y=challenger_wins?challenger_y:incumbent_y;
            if(candidate_y<local_y) {
                local=challenger_wins?challenger_trial:incumbent_trial;
                local_y=candidate_y;
            }
            // All ranks finish reading the old population before any write.
            MPI_Barrier(MPI_COMM_WORLD);
            std::memcpy(population.data()+static_cast<size_t>(rank)*dimension,local.data(),sizeof(double)*dimension);
            population.synchronize();
            MPI_Allgather(&local_y,1,MPI_DOUBLE,values.data(),1,MPI_DOUBLE,MPI_COMM_WORLD);
            history[generation]=*std::min_element(values.begin(),values.end());
        }
        double elapsed=sc::wall_time()-start_time,search_time=0;
        MPI_Reduce(&elapsed,&search_time,1,MPI_DOUBLE,MPI_MAX,0,MPI_COMM_WORLD);
        auto metrics=problem.detailed_metrics(local);
        if(std::abs(metrics.objective-local_y)>1e-10*std::max(1.,std::abs(local_y))) throw std::runtime_error("Final verification mismatch");
        double global_best=0;
        MPI_Allreduce(&metrics.objective,&global_best,1,MPI_DOUBLE,MPI_MIN,MPI_COMM_WORLD);
        int accepts=0;
        MPI_Reduce(&parameter_accepts,&accepts,1,MPI_INT,MPI_SUM,0,MPI_COMM_WORLD);
        if(rank==0) {
            std::cout<<std::setprecision(17)
                <<"Algorithm = MetaDE\nProtocol = shared-population8-paired-g50\n"
                <<"Task scale = "<<TNUM<<"\nSeed = "<<seed<<'\n'
                <<"MPI processes = 8\nActive schedules = 8\nLocal archive size = 0\n"
                <<"Initialization exact evaluations = 8\nSearch exact evaluations = 800\nFinal exact evaluations = 8\n"
                <<"Migration rounds = 0\nParameter accepts = "<<accepts<<'\n'
                <<"The best solution = "<<global_best<<"\nTime = "<<search_time<<" s\n";
            for(int g=0;g<=MAXGEN;++g) std::cout<<"CONVERGENCE,"<<g<<','<<history[g]<<'\n';
        }
        sc::print_global_metrics(metrics.objective,metrics);
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"MetaDE error: "<<e.what()<<'\n'; MPI_Abort(MPI_COMM_WORLD,1); return 1;
    }
}
