#pragma once
// Direct single-header integrations can opt into the original full defaults.
// The kit compiler defines all TWIN_* flags explicitly, including zeroes.
#ifndef TWIN_MAP
#define TWIN_MAP 1
#define TWIN_STOCK 1
#define TWIN_PICKER 1
#define TWIN_STARTING_ITEMS 0
#define TWIN_ICE 1
#define TWIN_PENGUIN 1
#define TWIN_PROPELLER 1
#define TWIN_EVENTS 1
#define TWIN_UNLOCKS 1
#endif
static bool customSuit(unsigned f){
    return f==0||(f==1&&TWIN_ICE)||(f==2&&TWIN_PENGUIN)||(f==3&&TWIN_PROPELLER);
}
