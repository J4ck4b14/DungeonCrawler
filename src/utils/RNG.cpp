#include "RNG.h"
namespace { thread_local std::mt19937* simulationEngine = nullptr; }
ScopedSimulationSeed::ScopedSimulationSeed(unsigned int seed) : engine_(seed), previous_(simulationEngine) { simulationEngine = &engine_; }
ScopedSimulationSeed::~ScopedSimulationSeed() { simulationEngine = previous_; }

RNG::RNG() {
	std::random_device rd;
	engine = std::mt19937(rd());
}

RNG::RNG(unsigned int seed) : explicitSeed_(true) {
	engine = std::mt19937(seed);
}

int RNG::NextInt(int min, int max) {
	std::uniform_int_distribution<int> dist(min, max);
	return dist(!explicitSeed_ && simulationEngine ? *simulationEngine : engine);
}

float RNG::NextFloat(float min, float max) {
	std::uniform_real_distribution<float> dist(min, max);
	return dist(!explicitSeed_ && simulationEngine ? *simulationEngine : engine);
}

bool RNG::Chance(float probability) {
	std::bernoulli_distribution dist(probability); 
	return dist(!explicitSeed_ && simulationEngine ? *simulationEngine : engine);
}