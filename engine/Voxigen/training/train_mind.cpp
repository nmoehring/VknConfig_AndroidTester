// Teaches the network in VoxMind.hpp, and writes it to VoxMindNetwork.hpp.
//
//   g++ -std=c++20 -Ofast -march=native -I../include train_mind.cpp ../VoxMind.cpp -pthread -o mind
//   ./mind <minutes> <file to write> [the file to go on from]
//
// A life is four minutes in a town where nobody has been before (see plaza.hpp). All that counts is
// how well everybody is on average: not thirsty, lonely, bored or sore.
#include "plaza.hpp"
#include "evolve.hpp"

using namespace voxigen;

int main(int count, char **args)
{
    return evolve(count, args, MindNetwork::SIZE, "LEARNED_MIND", "train_mind.cpp", 0.3,
                  [](const std::vector<double> &w)
                  {
                      MindNetwork n;
                      std::copy_n(w.begin(), MindNetwork::SIZE, n.weights.begin());
                      return n;
                  },
                  [](const MindNetwork &n, uint32_t seed, double, bool)
                  {
                      const Day d = day(n, seed);
                      return Result{1000 * d.well, d.thirsty > 0.5};
                  });
}
