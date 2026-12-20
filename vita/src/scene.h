// Realm scenes on the left: the glowing atom, the Photon field and the reactor, with particles and floating numbers.
#pragma once
#include <stdint.h>
#include "game.h"

enum { REALM_ATOMS, REALM_PHOTONS, REALM_RADIATION, REALM_COSMOS, REALM_TABLE, REALM_COUNT };

// scene rectangle (screen pixels)
#define SC_X 0.0f
#define SC_Y 52.0f
#define SC_W 444.0f
#define SC_H 492.0f
// the Photon field inside it (circle coordinates are field pixels)
#define PF_X 2.0f
#define PF_Y 112.0f
#define PF_W 440.0f
#define PF_H 380.0f

void scene_init(void);
void scene_update(double dt);
void scene_burst(float x, float y, uint32_t c, int n, float speed);  // particles
void scene_float(float x, float y, uint32_t c, const char *text);      // rising number
int scene_float_merge(uint32_t c, const char *text);                    // 1 = merged into the last young float
float scene_atom_pulse(void);
void scene_atom_hit(void);                                             // bounce the atom
void scene_draw_bg(int realm, double t, uint32_t accent); // accent: theme colour (0 = the realm's own)
void scene_draw_chroma(Game *g, double t, int sel);                    // the Prism's colored photons in the Photon field
// the Cosmos: sky objects (screen position and radius of object o, 0 when not in the sky), signal of the observation
int scene_cosmos_pos(Game *g, int o, double t, float *x, float *y, float *r);
void scene_draw_cosmos(Game *g, double t, int sel, float focus);
// the Periodic Table: element cell (z 1..118) on screen, the grid and the forges
void scene_table_cell(int z, float *x, float *y, float *w);
void scene_draw_table(Game *g, double t, int selZ);
void scene_draw_atom(Game *g, double t);
void scene_draw_photons(Game *g, double t, int sel);
void scene_draw_reactor(Game *g, double t);
void scene_draw_higgs(Game *g, double t, float *hx, float *hy);       // returns the boson's screen position
void scene_draw_fx(void);                                              // particles and numbers, on top
// atom centre and radius on screen (for hits)
#define ATOM_CX (SC_X + SC_W / 2)
#define ATOM_CY (SC_Y + 270.0f)
#define ATOM_R 112.0f
