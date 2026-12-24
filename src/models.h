/* models.h - authentic Atari-style Star Wars wireframe models and 2D vector
 * logos/cockpits, modeled after Atari's 1983 Star Wars & 1985 ESB cabinets.
 * Units: meters, x right, y up, z forward (nose points to +z).
 */
#ifndef RTJ_MODELS_H
#define RTJ_MODELS_H

#include "v3d.h"

extern model M_BIKE;          /* 74-Z Imperial speeder bike */
extern model M_RIDER;         /* Imperial Scout Trooper rider */
extern model M_WALKER_HEAD;   /* Original 1985 Atari ESB AT-ST head & hip blocks */
extern model M_WALKER_PORT;   /* Original ESB AT-ST flashing red/yellow front gun port */
extern model M_TIE_BODY;      /* TIE Fighter central cockpit ball & pylons */
extern model M_TIE_WINGS;     /* TIE Fighter hexagonal solar array wings */
extern model M_INT_BODY;      /* TIE Interceptor central cockpit ball & pylons */
extern model M_INT_WINGS;     /* TIE Interceptor forward-swept dagger wings */
extern model M_XWING_HULL;    /* Friendly Rebel X-Wing hull & S-foils */
extern model M_XWING_RED;     /* Rebel X-Wing red markings & nose band */
extern model M_XWING_ENG;     /* Rebel X-Wing blue engine glow */
extern model M_FALCON_HULL;   /* Full 3D Millennium Falcon YT-1300 saucer & mandibles */
extern model M_FALCON_TRIM;   /* Millennium Falcon red trim, cockpit canopy & radar dish */
extern model M_FALCON_ENG;    /* Millennium Falcon wide cyan sublight engine band */
extern model M_CRUISER;       /* Imperial-II Star Destroyer hull & bridge domes */
extern model M_CRUISER_ENG;   /* Imperial-II Star Destroyer glowing ion engines */
extern model M_MONCAL;        /* Rebel Mon Calamari Star Cruiser */
extern model M_MONCAL_ENG;    /* Mon Calamari engine cluster */
extern model M_TURRET;        /* Death Star II turbolaser wall turret */
extern model M_REACTOR;       /* Death Star II main reactor tower */
extern model M_GENERATOR;     /* Endor SLD-26 shield generator bunker & dish */
extern model M_BOLT_DEBRIS;   /* short stick, for debris */

void models_init(void);

/* Iconic Atari-style multi-color Star Wars craft drawers */
void draw_tie_fighter(vec3 pos, float yaw, float pitch, float roll, float scale, int hit);
void draw_tie_fighter_m(vec3 pos, const float rot[9], float scale, int hit);
void draw_tie_interceptor(vec3 pos, float yaw, float pitch, float roll, float scale, int hit);
void draw_tie_interceptor_m(vec3 pos, const float rot[9], float scale, int hit);
void draw_xwing_m(vec3 pos, const float rot[9], float scale);
void draw_millennium_falcon_3d(vec3 pos, const float rot[9], float scale, float t);
void draw_player_bike_3d(vec3 pos, float yaw, float pitch, float bank, float scale, float t);
void draw_star_destroyer(vec3 pos, float yaw, float pitch, float roll, float scale);
/* Star Destroyer heavy turbolaser turret that turns (yaw) and elevates (pitch)
 * toward its target; sd_turret_muzzle gives where its bolts leave. */
void draw_sd_turret(vec3 pos, const float sd_rot[9], float scale, float yaw, float pitch, int hit, int flash);
vec3 sd_turret_muzzle(vec3 pos, const float sd_rot[9], float scale, float yaw, float pitch);
void draw_moncal(vec3 pos, float yaw, float pitch, float roll, float scale);
/* Film-accurate ROTJ Rebel Fleet ships (for the hyperspace jump intro & space vistas) */
void draw_nebulon_b(vec3 pos, float yaw, float pitch, float roll, float scale);
void draw_corvette(vec3 pos, float yaw, float pitch, float roll, float scale);
void draw_transport(vec3 pos, float yaw, float pitch, float roll, float scale);
void draw_shuttle(vec3 pos, const float rot[9], float scale, float t);     /* Lambda shuttle, wings down */
void draw_executor(vec3 pos, float yaw, float pitch, float roll, float scale);  /* Super Star Destroyer, 300 units */
void draw_ywing_m(vec3 pos, const float rot[9], float scale);
void draw_awing_m(vec3 pos, const float rot[9], float scale);
void draw_bwing_m(vec3 pos, const float rot[9], float scale);

/* Original 1985 Atari ESB AT-ST Scout Walker (green 3D box legs + flashing red gun port) */
void draw_walker(vec3 pos, float yaw, float ph, float scale, int hit, int flash);

/* 74-Z Imperial Speeder Bike with white-armored Scout Trooper */
void draw_enemy_bike(vec3 pos, float yaw, float pitch, float roll, float scale);

/* Endor SLD-26 Shield Generator bunker with skyward cyan deflector shield beam */
void draw_generator(vec3 pos, int hit, float t);

/* Endor Imperial bunker (low armored trapezoid, gate with double doors) facing -z, turned by yaw */
void draw_endor_bunker(vec3 pos, float yaw);

/* Small Imperial ground laser turret bunker (for Endor Speeder Chase & Bunker waves) */
void draw_ground_turret(vec3 pos, float yaw, int hit, int flash);

/* Death Star II wall turret & reactor core with solid-face occlusion */
void draw_wall_turret(vec3 pos, float yaw, float pitch, float roll, float scale);
void draw_reactor(vec3 pos, float yaw, float scale, int r, int g, int b);

/* Endor giant redwood tree */
void draw_tree(float x, float z, float r, float h, int hit);
void draw_bush(float x, float z, float r, float vx, float vz, int solid);  /* undergrowth, faces (vx, vz) */

/* Death Star II under construction, 2D Atari color-vector style */
void draw_station2d(vp_dvg *d, float cx, float cy, float r, float k, float t);
/* the forest moon of Endor behind the station: limb, cloud bands, the night
 * side's edge. Nothing of it is drawn inside the station's disc (hx, hy, hr;
 * hr 0: none). */
void draw_endor2d(vp_dvg *d, float cx, float cy, float r, float k, float hx, float hy, float hr);

/* Player cockpit views: ORIGINAL, COCKPIT (movie interiors), and EXTERIOR */
void draw_bike_view(vp_dvg *d, float sway, float bob, float steer);
void bike_view_muzzle(float sway, float bob, float steer, float *x, float *y);   /* its cannon's mouth on the screen */
void draw_bike_cockpit(vp_dvg *d, float sway, float bob, float steer, float t);
/* The Millennium Falcon's mandibles ahead, in the ESB (1985) look (ORIGINAL view) */
void draw_falcon_view(vp_dvg *d, float sway_x, float sway_y, float bank_rad);
/* Movie-accurate ROTJ Millennium Falcon conical spiderweb canopy cockpit */
void draw_falcon_cockpit(vp_dvg *d, float sway_x, float sway_y, float bank_rad, float t);
/* Movie-accurate ROTJ AT-ST armored twin-viewport interior cockpit */
void draw_walker_cockpit_interior(vp_dvg *d, float sway, float bob, float aimx, float aimy, float t);

/* Authentic Atari & Return of the Jedi 2D vector emblems */
void draw_rotj_logo(vp_dvg *d, float cx, float cy, float scale, float k);
void draw_starwars_logo(vp_dvg *d, float cx, float cy, float scale);
void draw_atari_logo(vp_dvg *d, float cx, float cy, float scale);

/* the shield bunker level: stormtroopers (kind 0 heavy rifle, 1 E-Web),
 * the shield generator towers, the bunker's ruin */
void draw_trooper(vec3 pos, float yaw, float head, int kind, float run, float t, int fire, int hit);   /* head: where it runs (world heading) */
void draw_shield_gen(vec3 pos, float t, int hit, float dmg);
void draw_bunker_ruin(vec3 pos, float t);

/* Admiral Ackbar's vector portrait (the briefing after the space battle):
 * (cx, cy) middle of the head, s its scale, t seconds, talk 0..1, a brightness */
void draw_ackbar(vp_dvg *d, float cx, float cy, float s, float t, float talk, float a);

/* Foreground waving Ewok (Wicket style) for the Endor village arrival:
 * call draw_ewok_occlude before v3d_flush() so background village lines stay
 * hidden behind him, then draw_ewok after v3d_flush(). wave in -1..1. */
void draw_ewok_occlude(float cx, float cy, float s, float wave);
void draw_ewok(vp_dvg *d, float cx, float cy, float s, float t, float wave, float a);

/* Animated 3D Atari Flight Yoke for the Rebel Training Manual */
void draw_yoke_3d(vp_dvg *d, float cx, float cy, float scale,
                  float turn, float push, float yaw_view, int trig_lit, int thumb_lit);

#endif
