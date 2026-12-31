#ifndef PENOS_PPK_ID
#define PENOS_PPK_ID "com.example.hello"
#endif
#include "penos_sdk.h"

int main(int argc, char **argv) {
    char msg[256];
    const char *who = argc > 1 ? argv[1] : "world";
    snprintf(msg, sizeof msg, "Hello %s from PPK %s (sdk %s)", who, PENOS_PPK_ID,
             PENOS_SDK_VERSION);
    penos_log(msg);
    printf("%s\n", msg);
    penos_state_set("hello_last", msg);
    penos_notify(msg);
    return 0;
}
