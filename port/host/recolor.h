/* The colours of players 5 to 8 (recolor.c): teal, Tyrian purple, orange-red and white, made from the player's own disc
 * art as it loads. Colours are the game's class_id numbers: 0-3 are the disc's own; their models are left alone. */
#ifndef PORT_RECOLOR_H
#define PORT_RECOLOR_H
#ifdef __cplusplus
extern "C" {
#endif

void recolor_rgb(int colour, unsigned char* rgb);   /* one colour of the art of pc_base_color[colour] */
void recolor_model(int model, int colour);          /* a hero's own model that was just loaded, in place */
/* all eight colours: what a hero's own attacks show takes the hero's colour, what an item shows does not */
void recolor_effects(int model, int colour);        /* a hero's effects file that was just loaded, in place */
void recolor_glow(int model, int colour);           /* a hero's model: the glow of its hand is a picture everybody shares... */
int recolor_hero_bind(int texidx, int stage);       /* ...so it is drawn from a copy (pb_texture.c); 0: not one of those */
/* 2D art shared by everybody is drawn from a recoloured copy: binds it to the texture map; 0: draw the original */
int recolor_bind(int texidx, int colour, int stage);
/* added to a colour: every hue becomes the hero's, as in a hero's magic */
#define RECOLOR_GLOW 16
/* A node of the scene with a colour in its extra_byte (the game never uses that) is drawn from copies in it, 0: as painted.
 * pb_objregs.cpp sets this while it draws the node */
extern int recolor_node;

#ifdef __cplusplus
}
#endif
#endif
