/* A LANceGS receive queue can lose the first reply immediately after init.
 * Retry only address resolution. Never replay a session or a file read. */
static u8 resolvePeer(void) {
    u8 attempts=3;
    while (attempts--) {
        if (arpRequest() && awaitPacket(0)) return 1;
    }
    return 0;
}
