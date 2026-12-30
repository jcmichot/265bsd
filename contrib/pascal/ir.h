/* Each body follows its nested declarations. References carry lexical
 * depth and frame offset, never addresses of paged symbol records. */
enum { VALUE = 64, REF, ARRAY, PROC, FUNC, CONSTANT, ALIAS, PRINT, LINE, BODY };
enum { NUM = 1, LOGIC, CHARACT };
#define REQUIRE(x)                                                                             \
    do {                                                                                       \
        if (!(x))                                                                              \
            return 0;                                                                          \
    } while (0)
