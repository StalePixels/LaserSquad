/* What the files of the computer's player share. */
#ifndef AI_H
#define AI_H

/* Where a scenario has its tables. */
typedef struct {
    uint16_t nodes_n;
    uint16_t likes;                 /* [kind][area]: how much a unit likes to go there. 0: none */
    uint16_t worth;                 /* [type of thing] of the one that carries it. 0: none */
    uint16_t ranges;                /* [2] distances for the kind of shot */
    uint16_t doors;                 /* [8] tiles that it breaks */
    uint16_t rounds;                /* round_t */
    uint16_t links;                 /* for each node: size, and pairs of node and length */
    uint16_t areas;                 /* [][5] first row, last row + 1, columns, number; 255 */
    uint16_t nodes;                 /* pos_t */
    uint16_t lengths, lengths_2;           /* lengths between areas, half a square */
    uint8_t deep;                   /* the most legs of a way */
    uint8_t within;                 /* the most length in one area */
    uint8_t found;                  /* it leaves out nodes that it cannot reach */
} ai_t;

typedef struct {
    uint8_t next;                   /* the place in stops[] */
    uint8_t stops[7];
    uint8_t flags;
    uint8_t kind;
} round_t;

#define ORDER_ALL   0x01            /* no points kept back */
#define ORDER_HALF  0x02            /* half of them */
#define ORDER_CARE  0x04            /* not into a line of fire */
#define ORDER_ROUND 0x08            /* only the round */
#define ORDER_CHASE 0x10            /* scenario 5: runs to what it sees */

extern const ai_t ai_places[7];
extern const ai_t *ai;
extern round_t *order;
extern uint8_t goal, target, reserve, arrived;
extern pos_t heading;
extern uint8_t cover_ap;

#define PLACE_OF(id) (PLACE(id)->at)
uint8_t goes_on(void);
uint8_t face(void);
void go(void);
void around(pos_t p);
void ai_fire(void);
uint8_t knows(void);
void sees(void);
void turns_round(void);
void s4_turn(void);
void s4_bite(void);

#endif
