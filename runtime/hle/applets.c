// The Switch's library applets the game starts through the SDK - the user selector, the offline web page. Our am
// service runs no applets (ILibraryAppletCreator answers but nothing ever launches), so the SDK's call would wait on
// the applet forever: these replace the SDK functions themselves with the answer the applet would give.
#include <stdio.h>
#include <string.h>

#include "../hle.h"

extern const uint8_t g_user_id[16];  // runtime/services/acc.c: the one user

// nn::account::ShowUserSelector(nn::account::Uid *out, const nn::account::UserSelectionSettings &) -> nn::Result.
// Paper Mario: The Origami King asks at its title screen ("Press any button") which user plays: the one user, as a
// console with a single user that skips the selector.
HLE_FUNC("_ZN2nn7account16ShowUserSelectorEPNS0_3UidERKNS0_21UserSelectionSettingsE", account_show_user_selector) {
    uint64_t out = c->x[0];
    if (out) memcpy((void *)(uintptr_t)out, g_user_id, 16);
    static int said;
    if (!said++) LOG("[account] user selector: the one user picked\n");
    c->x[0] = 0;
}

// nn::web::ShowOfflineHtmlPage(nn::web::OfflineHtmlPageReturnValue *out, const nn::web::ShowOfflineHtmlPageArg &arg)
// -> nn::Result: a page from the game's own html document (its manual, the legal notices) in the web applet. Not
// shown: the page closes at once, as if the player had closed it (the return value as its constructor left it).
HLE_FUNC("_ZN2nn3web19ShowOfflineHtmlPageEPNS0_26OfflineHtmlPageReturnValueERKNS0_22ShowOfflineHtmlPageArgE", web_show_offline) {
    uint64_t arg = c->x[1];
    char url[128] = "";
    if (arg) snprintf(url, sizeof url, "%s", (const char *)(uintptr_t)arg);  // (the arg starts with the page's path)
    for (char *p = url; *p; p++) if ((unsigned char)*p < 0x20 || (unsigned char)*p >= 0x7f) { *p = 0; break; }
    LOG("[web] offline page \"%s\": not shown (no web applet)\n", url);
    c->x[0] = 0;
}

// nn::hid::ShowControllerSupport(ControllerSupportResultInfo *out, const ControllerSupportArg &arg) -> nn::Result: the
// controller applet, connecting the players' controllers. Pikmin 3 Deluxe opens it from its pause menu's Play Co-op, and
// the SDK's call waited on it forever (the game froze). Only player 1 is connected here (runtime/hle/input.c), so:
// as if the player backed out of the applet - canceled (nn::hid::ResultControllerSupportCanceled, 202-3101); with one
// player asked for, that player confirmed (out: the count 1, controller No. 1).
HLE_FUNC("_ZN2nn3hid21ShowControllerSupportEPNS0_27ControllerSupportResultInfoERKNS0_20ControllerSupportArgE",
         hid_show_controller_support) {
    uint8_t *out = (uint8_t *)(uintptr_t)c->x[0];
    const uint8_t *arg = (const uint8_t *)(uintptr_t)c->x[1];
    int min = arg ? (int8_t)arg[0] : 1, max = arg ? (int8_t)arg[1] : 1;
    bool one = min <= 1;
    if (out) {
        memset(out, 0, 8);
        out[0] = one ? 1 : 0;  // (player count; then the NpadIdType picked, 0 = No. 1)
    }
    LOG("[applet] controller applet (players %d..%d): %s\n", min, max, one ? "player 1 confirmed" : "canceled (only player 1 is connected)");
    c->x[0] = one ? 0 : (3101u << 9 | 202u);
}
