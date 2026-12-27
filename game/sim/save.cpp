#include "game/sim/sim.h"
namespace gb::sim { void Sim::save(ByteWriter&) const {} bool Sim::load(ByteReader&, JobSystem&) { return false; } }
