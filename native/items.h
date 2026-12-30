#ifndef NATIVE_ITEMS_H
#define NATIVE_ITEMS_H

#include <stddef.h>

/* menu2.c checks the live character's game flags. Several separate flags
   share a picture and description. Keep their identities in the editor. */
enum { ITEM_FIRST_FLAG=51, ITEM_COUNT=34, ITEM_LAST_FLAG=ITEM_FIRST_FLAG+ITEM_COUNT-1 };
static inline const char *itemName(int flag){
    static const char *const names[]={
        "Naboo Fusion Coil","Servo Control System","Mass Coupler","Hydrospanner",
        "Fuel Converter A","Fuel Converter B","City Tour Tickets","Engine Binder",
        "Repulse Booster","Otoh Gunga Pass","Otoh Gunga Pass","Juri Juice","Juri Juice",
        "50 Peggats","Plasma Ignition Capacitor","Water Flask","Water Flask",
        "Republic Credits","Few Republic Credits","Single Chokie","Box of Chokie",
        "Electrobinoculars","Republic Credits","Dragon Tooth",
        "White Key (Theed)","Green Key (Theed)","Yellow Key (Theed)",
        "Blue Key (Theed)","Red Key (Theed)","White Key (Coruscant)",
        "Red Lift Key (Coruscant)","Red Lift Key (Coruscant)",
        "Red Lift Key (Coruscant)","Red Lift Key (Coruscant)"
    };
    _Static_assert(sizeof names/sizeof *names==ITEM_COUNT,"inventory labels");
    return flag>=ITEM_FIRST_FLAG && flag<=ITEM_LAST_FLAG?names[flag-ITEM_FIRST_FLAG]:NULL;
}

/* SPECIAL 18 uses HUD message numbers, not inventory flags. For example,
   154 and 155 both say Fuel Converter, and 181 announces a Pass key. */
static inline const char *itemMessageName(int code){
    static const char *const keys[]={"White Key","Green Key","Yellow Key","Blue Key",
        "Red Key","Power Override Key","Misc Key","Secret Key"};
    if(code>=28 && code<=35)return keys[code-28];
    if(code<150 || code>182)return NULL;
    if(code==154 || code==155)return "Fuel Converter";
    if(code==160)return "Bubble Lift Key";
    if(code==164)return "Paddy Frog";
    if(code>=173 && code<=177)return keys[code-173];
    if(code==178)return "Security Key";
    if(code==179)return "White Key";
    if(code==180)return "Secret Key";
    if(code==181)return "Pass key";
    if(code==182)return "Red Lift Key";
    return itemName(code-99+(code>=162));
}
#endif
