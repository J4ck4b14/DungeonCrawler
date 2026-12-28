// Thin RNG wrapper. Seeded construction is used by tests and validation reports;
// the default constructor uses platform entropy for ordinary play.

#pragma once
#include <random>

// Reproducible override for existing default-constructed gameplay streams.
// Explicitly seeded RNGs (e.g. encounter generation) remain independent.
class ScopedSimulationSeed {
public:
 explicit ScopedSimulationSeed(unsigned int seed);
 ~ScopedSimulationSeed();
 ScopedSimulationSeed(const ScopedSimulationSeed&) = delete;
 ScopedSimulationSeed& operator=(const ScopedSimulationSeed&) = delete;
private:
 std::mt19937 engine_;
 std::mt19937* previous_;
};

class RNG {
public:
	RNG();
	explicit RNG(unsigned int seed);

	int NextInt(int min, int max);
	float NextFloat(float min, float max);
	bool Chance(float probability);

private:
	std::mt19937 engine;
	bool explicitSeed_ = false;
};
