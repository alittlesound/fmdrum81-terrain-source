// Morph blends toward the kit that "Morph kit" names, not always slot 01 (fixed in 1.4.1).
// Two engine copies hold the same kits; slot 06 is made very different. With Morph at full, the copy aimed at slot 06
// must sound different from the copy aimed at slot 01, and aiming it back at slot 01 must make them match again.
#include <cstdio>
#include <cmath>
#include <initializer_list>
#include "fmd_api.h"
#include "generated/Layout.h"
extern "C" const FmdApi* const fmd_engines[];
using namespace fmd;

static double Diff(const FmdApi* a, const FmdApi* b)
{
  float L1[64], R1[64], x1[64], y1[64], L2[64], R2[64], x2[64], y2[64]; double d = 0;
  for (int i = 0; i < 200; i++) a->render(L1, R1, x1, y1), b->render(L2, R2, x2, y2);   // let the morph settle
  a->seqTriggerVoice(0, 100, 60); b->seqTriggerVoice(0, 100, 60);
  for (int i = 0; i < 300; i++) {
    a->render(L1, R1, x1, y1); b->render(L2, R2, x2, y2);
    for (int k = 0; k < 64; k++) d += std::fabs(L1[k] - L2[k]) + std::fabs(R1[k] - R2[k]);
  }
  return d;
}

int main()
{
  const FmdApi* a = fmd_engines[0]; const FmdApi* b = fmd_engines[1];
  a->init("/tmp/fmd_data"); b->init("/tmp/fmd_data");
  for (const FmdApi* e : { a, b }) {
    e->kitLoad(0);
    const int keepVol = e->getParam(PAR_VOL1), keepTune = e->getParam(8);
    e->setParam(8, keepTune > 64 ? 0 : 127); e->setParam(PAR_VOL1, keepVol > 64 ? 10 : 127);   // slot 06: another sound
    e->kitStore(5);
    e->kitLoad(0);
    e->setParam(PAR_MORPH, 255);
  }
  int lo, hi; a->paramRange(PAR_MORPH_KIT_DEST, &lo, &hi);
  a->setParam(PAR_MORPH_KIT_DEST, 5); b->setParam(PAR_MORPH_KIT_DEST, 0);
  const double toSix = Diff(a, b);
  a->setParam(PAR_MORPH_KIT_DEST, 0);
  const double back = Diff(a, b);
  printf("Morph kit range %d..%d; slot 06 vs 01: difference %.3f; both slot 01: difference %.6f\n", lo, hi, toSix, back);
  const bool ok = lo == 0 && hi == 63 && toSix > 1.0 && back < 1e-6;
  printf("%s\n", ok ? "MORPH TARGET OK" : "MORPH TARGET WRONG");
  return ok ? 0 : 1;
}
