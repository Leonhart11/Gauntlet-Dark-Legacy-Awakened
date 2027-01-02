/* What the endless content pays and costs, all in one place, in Garm's Seals (trials.h SEALS_NAME). Used by trials.c and rewards.c. */
#ifndef PORT_PRICES_H
#define PORT_PRICES_H

/* ---- what a level of the random portal pays for each of its modifiers, in the order of trials.h's TR_ numbers ----
 * NEVER: never picked. Shared Damage pays this for each hero. The Golden Thief pays only when he is caught (THIEF_PAY) and never comes alone */
#define NEVER -1
#define MOD_PAY \
    {"Double Enemies", 10}, {"Fast Enemies", 10}, {"Bad Food", 10}, {"Shared Damage", 2}, {"Red Death", 10}, {"Super Red Death", 20}, \
    {"Black Death", 15}, {"Super Black Death", 20}, {"Only Junk", 10}, {"Random Items", 5}, {"Super Bomb", 10}, {"Super Enemy", 15}, \
    {"No Magic", 5}, {"No Turbo", 10}, {"No Items", 5}, {"Glass Heroes", 10}, {"Exploding Enemies", 10}, {"Elites", 15}, {"Vampires", 10}, \
    {"Time Limit", 15}, {"Golden Thief", 0}, \
    {"Lethal Traps", 5}, {"Pickpockets", 5}, {"King Barrels", 5}, {"King Generals", 15}, {"Last Breath", 10}, {"Bad Air", 10}, \
    {"Meteors", 15}, {"Super Generators", 10}, {"Hot Potato", 10}, {"Stay Close", 10}, {"Darkness", 10},

/* ---- the difficulty: percent more for each step above the first. It counts in the boss rush too ----
 * The pay of a level: the modifiers together, then PAY_BONUS, then this, then the share that was defeated */
#define TIERS 10
#define TIER_HEALTH 30
#define TIER_DAMAGE 20
#define TIER_PAY 20
#define TIER_GOLD 20          /* gold, in the game's own levels only: the portals pay Seals. Experience goes by the hit, so more health is more of it already */

#define GLASS 2.0f            /* Glass Heroes: times the damage they do and take */
#define BOOM_FUSE 1.2f        /* Exploding Enemies: seconds after they fall */
#define BOOM_REACH 6.0f
#define BOOM_HURT 15.0f       /* times what the level's enemies do; a suicide bomber's is 50 */
#define BOOM_DOWN 6.0f        /* seconds after a blast threw a hero down in which another one only hurts */
#define BOOM_CROWD 1.0f       /* seconds after a full blast in which more of them ... */
#define BOOM_MORE 0.25f       /* ... do this part of the damage: a whole group falls at once */
#define ELITE_ONE_IN 10
#define ELITE_HEALTH 5.0f
#define VAMPIRE_HEALS 0.25f   /* of its full health with every hit */
#define THIEF_PAY 15          /* for everybody, when he is caught and the level is completed; the difficulty counts */
#define THIEF_COMES 15.0f     /* seconds after the level begins */
#define THIEF_HEALTH 3.0f
#define THIEF_FAST 8.8f       /* units a second; a hero's are 5 to 12.5. He tires until he has THIEF_SLOW */
#define THIEF_SLOW 4.5f
#define THIEF_TIRES 70.0f     /* seconds until then */
#define TIME_LEAST 90.0f      /* Time Limit: seconds, and more for the size of the level */
#define TIME_FOR_ONE 1.0f     /* ... for everything there is to defeat */
#define TIME_FOR_WAY 0.25f    /* ... for every unit the level is wide and long, TIME_MOST_WAY of them at most */
#define TIME_MOST_WAY 1200.0f

/* ---- the modifiers of trialmods.c ---- */
#define TRAP_STEP 0.05f       /* Lethal Traps: of the full health, and as much more for each hit after it, whoever it hits */
#define TRAP_MOST 0.5f
#define TRAP_SECS 6.0f        /* without anybody hit, and it begins anew */
#define STEAL 15              /* Pickpockets: gold with every hit ... */
#define STEAL_MOST 100        /* ... and what one enemy can carry */
#define KING_REACH 1.6f       /* King Barrels: times the reach and the damage */
#define KING_HURT 2.5f
#define CROWN_REACH 20.0f     /* King Generals */
#define CROWN_HURTS 1.5f      /* times what allies in the ring do, and take */
#define CROWN_TAKES 0.6f
#define BREATH_AT 0.3f        /* Last Breath: this part of the health is left */
#define BREATH_HURTS 1.5f
#define BREATH_PACE 1.5f
#define CLOUD_ONE_IN 4        /* Bad Air */
#define CLOUD_SECS 6.0f
#define CLOUD_REACH 4.5f
#define CLOUD_HURT 0.02f      /* of the full health, twice a second */
#define METEOR_WAIT 5.0f      /* seconds between two, and up to METEOR_MORE on top */
#define METEOR_MORE 4.0f
#define METEOR_FALLS 1.5f     /* its shadow grows that long */
#define METEOR_REACH 6.5f
#define METEOR_HURT 0.3f      /* of the full health */
#define METEOR_ENEMY 0.8f     /* of an enemy's */
#define SUPER_FAST 3          /* Super Generators: times as fast ... */
#define SUPER_CAP 24          /* ... twice as many enemies, but never more than this */
#define SUPER_TAKES 0.25f     /* times what heroes do to it */
#define SUPER_PAY 5           /* Seals for each that is destroyed, when the level is completed; the difficulty counts */
#define POT_SECS 10.0f        /* Hot Potato */
#define POT_HURT 0.25f        /* of the full health, as much more for each pass, at most POT_MOST */
#define POT_MOST 0.75f
#define POT_FASTER 0.25f      /* the countdown, for each pass */
#define POT_REACH 6.0f        /* of the blast */
#define POT_ONE_IN 5          /* enemies that drop one */
#define POT_APART 5.0f        /* seconds between two drops at least */
#define POT_LIES 25.0f        /* seconds until one that nobody took is gone */
#define CLOSE_FAR 20.0f       /* Stay Close: units between the two of a pair */
#define CLOSE_WAIT 2.0f       /* seconds that are free */
#define CLOSE_HURT 0.015f     /* of the full health every second */
#define LIGHT_HERO 13.0f      /* Darkness: units around a hero */
#define LIGHT_TURBO 14.0f     /* more after an attack with turbo */
#define LIGHT_MAGIC 34.0f     /* around a potion */
#define LIGHT_SECS 4.0f

/* ---- the modifier tokens, in blank ones ----
 * Any token is sold for TOKEN_SELL. A token of a modifier costs TOKEN_CHEAP, and one more for every TOKEN_STEP Seals that it pays */
#define TOKEN_SELL 1
#define TOKEN_CHEAP 2
#define TOKEN_STEP 8
#define TOKEN_MOST 999

#define PAY_BONUS 10          /* percent more for each modifier after the first */
#define FULL_PAY_SHARE 60     /* percent of what the level holds at its start to defeat for all of it */
#define LEAST_PAY 40          /* percent of the pay for nothing defeated; between the two it grows evenly */
#define GEN_COUNTS 3          /* a generator counts as this many enemies placed in the level */
#define MOST_DOUBLED 10000    /* Only Junk: gold that is doubled, at most */
#define LEVELS_LOST 3         /* Black Death and Super Black Death: what a hero can lose on one way through the portal */

/* ---- the boss rush: the bosses in the order they come, and the pay for each ---- name, world (the boss is its last level), Seals */
#define RUSH_BOSSES \
    {"Lich", 7, 8}, {"Dragon", 2, 10}, {"Chimera", 1, 12}, {"Plague Fiend", 11, 14}, {"Spider Queen", 4, 16}, {"Genie", 3, 18}, \
    {"Yeti", 9, 20}, {"Wraith", 10, 22}, {"Skorne", 5, 30}, {"Skorne, Second Fight", 6, 35}, {"Garm", 8, 45},

#define RUSH_STREAK 5         /* percent more for each boss beaten in a row before this one */
#define RUSH_FINISH 50        /* Seals more for all of the bosses in one run */

/* ---- prestige (prestige.h) ---- */
#define PRESTIGE_MOST 5         /* times for each character */
#define PRESTIGE_PAY 10         /* percent more Seals for each, from random levels and boss rushes */

/* ---- the rewards, in the order of rewards.h's RW_ numbers ----
 * name, name in the file, price of the first step, how much more it costs after every so many steps, steps at most, what one step adds,
 * what a hero has without any, unit, what it does, the same with %s for what the next step adds (rewards_about puts
 * it in). The menus' letters have no + and no colon: such a sign would be a gap. 0 steps: not for sale, what was bought before counts on) */
#define HEAL_AFTER 3.0f       /* seconds without a hit before Healing works */
/* Speed ends at 1399: above about 1900 heroes were seen standing where there is no floor */
#define SPEED_ENDS 1399
#define STAT_RISES 10         /* Strength, Armor, Magic, Speed: 1 Seal more after every so many buys */
#define RATE_MOST 999         /* percent, EXP Rate and Gold Rate: the last step brings 4 (it was 9975) */
#define RATE_PARTS 5          /* EXP Rate, Gold Rate: 5% a step. Up to 1.1.0-beta3 a step was 25%, and files and messages still count those */
#define REWARD_PRICES \
    {"Key Capacity", "Keys", 5, 0, 1, 90, 1, 9, "", "Carry more keys", "Carry %s more key"}, \
    {"Potion Capacity", "Potions", 3, 0, 1, 90, 1, 9, "", "Carry more potions", "Carry %s more potion"}, \
    {"Extra Max Health", "Health", 5, 0, 1, 450, 200, 0, "", "Raises your maximum health", "Raises your maximum health by %s"}, \
    {"Extra Max Strength", "Strength", 3, 1, STAT_RISES, 900, 10, 999, "", "How high your Strength can go. Its points cost gold", "Raises only the limit by %s. Points up to it cost gold"}, \
    {"Extra Max Armor", "Armor", 3, 1, STAT_RISES, 900, 10, 999, "", "How high your Armor can go. Its points cost gold", "Raises only the limit by %s. Points up to it cost gold"}, \
    {"Extra Max Magic", "Magic", 3, 1, STAT_RISES, 900, 10, 999, "", "How high your Magic can go. Its points cost gold", "Raises only the limit by %s. Points up to it cost gold"}, \
    {"Extra Max Speed", "Speed", 3, 1, STAT_RISES, 40, 10, 999, "", "How high your Speed can go. Its points cost gold", "Raises only the limit by %s. Points up to it cost gold"}, \
    {"EXP Rate", "Experience", 10, 1, 1, 40 * RATE_PARTS, 25 / RATE_PARTS, 0, "%", "Gain more experience", "Gain %s more experience"}, \
    {"Gold Rate", "Gold", 10, 1, 1, 40 * RATE_PARTS, 25 / RATE_PARTS, 0, "%", "Find more gold", "Find %s more gold"}, \
    {"Health Regen", "Healing", 5, 1, 1, 50, 0.1f, 0, "%", "Heals you while nothing hits you", "%s more health a second while nothing hits you"}, \
    {"Life Steal", "LifeSteal", 5, 1, 1, 50, 0.1f, 0, "%", "Damage you deal heals you", "%s more of the damage you deal heals you"}, \
    {"Potion Range", "PotionRange", 5, 0, 1, 199, 5, 0, "%", "Potions reach farther", "Potions reach %s farther"}, \
    {"Turbo Rate", "Turbo", 5, 1, 1, 33, 3, 0, "%", "Your turbo meter fills faster", "Your turbo meter fills %s faster"},

/* The endless Speed: attacks and throws play in 0.75 of the time (the original's, action.c animscale; measured,
 * 12 to 17% more throws, as the steps between two moves stay), and walking as with this much
 * more Speed, also above what the hero's Speed can be, but never faster than SPEED_ENDS */
#define ENDLESS_WALK 530
#define IN_WORDS2(n) #n
#define IN_WORDS(n) IN_WORDS2(n)

/* ---- items that never run out: name, price, type, flags, what buying one hands over (uses, or seconds), what it does ----
 * A line's place is its bit in the online message: new ones go to the end. In the hero's file they stand by type and flags.
 * Not for sale: Invulnerable, Gold Invulnerable, Hand of Death, Health Vampire (nothing could hurt the hero any more), Stop Time,
 * Shrink Enemies, Turbo, Mikey, Five Way Shot, Gas Mask (it starts the hourglass) and what belongs to a quest */
#define ENDLESS_PRICES \
    {"X Ray", 75, 9, 0x2, 0, 120, "See what is inside chests"}, \
    {"Levitation", 75, 9, 0x1, 0, 60, "Floor traps can't hurt you"}, \
    {"Light Amulet", 200, 5, 0x3, 0, 90, "Adds light to your attacks"}, \
    {"Acid Amulet", 200, 5, 0x4, 0, 90, "Adds acid to your attacks"}, \
    {"Fire Amulet", 200, 5, 0x1, 0, 90, "Adds fire to your attacks"}, \
    {"Electric Amulet", 200, 5, 0x2, 0, 90, "Adds lightning to your attacks"}, \
    {"Reflective Shot", 200, 5, 0x200000, 0, 90, "Your shots bounce off walls"}, \
    {"Speed", 350, 9, 0x10000, 4, 40, "Attack faster and walk as with " IN_WORDS(ENDLESS_WALK) " more Speed, up to " IN_WORDS(SPEED_ENDS)}, \
    {"Growth", 350, 9, 0x100, 0, 30, "Grow big and hit twice as hard"}, \
    {"Super Shot", 350, 5, 0x100000, 5, -1, "Bolts that fly through enemies"}, \
    {"Fire Breath", 350, 9, 0x10, 5, -1, "Breathe fire at enemies in front"}, \
    {"Electric Breath", 350, 9, 0x40, 5, -1, "Breathe lightning at enemies in front"}, \
    {"Acid Breath", 350, 9, 0x20, 5, -1, "Breathe acid at enemies in front"}, \
    {"Reflective Shield", 500, 6, 0x20000, 0, 30, "Enemy shots bounce off you"}, \
    {"Halo", 500, 6, 0x80000, 0, 120, "Touch Death to drain his health, except from modifiers"}, \
    {"Phoenix", 500, 9, 0x80, 0, 45, "A phoenix at your side shoots fire"}, \
    {"Rapid Fire", 800, 5, 0x20000000, 0, 30, "Throw your weapon faster"}, \
    {"Fire Shield", 800, 6, 0x200000, 0, 15, "Burns enemies that touch you"}, \
    {"Electric Shield", 800, 6, 0x400000, 0, 15, "Shocks enemies that touch you"}, \
    {"Invisible", 800, 9, 0x4, 0, 15, "Enemies don't notice you"}, \
    {"Thunder Hammer", 1500, 5, 0x10000000, 3, -1, "A blow that hurts all enemies near you"}, \
    {"Three Way Shot", 1500, 5, 0x80000, 0, 45, "Throw three shots at once"},
#endif
