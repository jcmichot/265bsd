/* Prefix the already captured left operand with a runtime operation.
 * Set handles are biased by one. Zero denotes the empty set. */
static void prefix(int at, const char *op)
{
    int n = strlen(op);
    if (offsetUsed + n + 2 >= sizeof(offsetText))
        error("set expression length");
    memmove(offsetText + at + n, offsetText + at, offsetUsed - at + 1);
    memcpy(offsetText + at, op, n);
    offsetUsed += n;
}
static void constructor(void)
{
    int at = offsetUsed, x;
    next();
    emit("0");
    while (!eq("]")) {
        prefix(at, "z22(");
        emit(",");
        x = offsetUsed;
        emit("ix(");
        if (expression(2) != 1)
            error("set ordinal");
        emit(")");
        if (eq("..")) {
            next();
            prefix(x, "z21(");
            emit(",ix(");
            if (expression(2) != 1)
                error("set ordinal");
            emit("))");
        } else {
            prefix(x, "z20(");
            emit(")");
        }
        emit(")");
        if (!eq(","))
            break;
        next();
    }
    need("]");
}
static int setop(int at, int i, int t, int p)
{
    static const char *f[] = {"z28(", "z29(", "", "", "z26(", "z27(", "z22(", "z23(", "z24("};
    if (i == 12) {
        if (t != 1)
            error("membership type");
        prefix(at, "z25(ix(");
        emit(")");
    } else {
        if (i > 8 || !*f[i])
            error("set operator");
        prefix(at, f[i]);
    }
    emit(",");
    next();
    if (expression(p + 1) != 4)
        error("set expected");
    emit(")");
    return i >= 6 && i <= 8 ? 4 : 1;
}
static void allocation(void)
{
    int create = eq("new");
    next();
    need("(");
    if (variable() != 5)
        error("pointer expected");
    emit(create ? "pn(" : "pf(");
    {
        int size = width;
        addressExpr();
        if (create) {
            emit(",");
            num(size);
        }
    }
    need(")");
    emit(");");
}
