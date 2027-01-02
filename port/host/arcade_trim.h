/* The tigress's and the hyena's hands in the scenes (arcade_gl.c) have a ring of long fur at the wrist that stands out around
 * the sleeve, which it should not. The pictures in arcade.pak and home.pak stay as they are; the ring is cut off
 * when one is read. The jackal holds everything in the same way and has no such ring, so its outline says how far fur may
 * reach; it fades out a few pixels farther. */
#ifndef PORT_ARCADE_TRIM_H
#define PORT_ARCADE_TRIM_H
#ifdef __cplusplus
extern "C" {
#endif

typedef struct TrimPic {
    unsigned char* data;     /* two BC3 pictures, one after the other: the light of the room, the light of the tube */
    int x, y, w, h;          /* its place, as in the pak; w and h are multiples of 4 */
} TrimPic;

/* the name of the picture whose outline counts for this one; 0: this one stays as it is */
int arcade_trim_like(const char* name, char out[9]);
void arcade_trim(const TrimPic* p, const TrimPic* like);

#ifdef __cplusplus
}
#endif
#endif
