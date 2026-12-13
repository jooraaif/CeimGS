/*
 CeimGS - Fixed hazard callback execution

 Execute reconstructed fixed-object callback operations.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_fixed_callback_executor.h"

#include <string.h>

#include "rastan_fixed_callback_program.inc"

enum
{
    RAST_FIXED_CALLBACK_MAX_STEPS = 20000,
    RAST_FIXED_CALLBACK_CALL_DEPTH = 64,
    RAST_FIXED_CALLBACK_STACK_BYTES = 256
};

typedef struct RastanFixedCallbackCpu
{
    uint16_t a, x, y;
    bool c, z, n;
    uint8_t stack[RAST_FIXED_CALLBACK_STACK_BYTES];
    uint8_t sp;
    uint16_t returns[RAST_FIXED_CALLBACK_CALL_DEPTH];
    uint8_t returnDepth;
} RastanFixedCallbackCpu;

static const RastanFixedCallbackInsn *find_insn(uint16_t pc)
{
    size_t lo = 0, hi = RAST_FIXED_CALLBACK_PROGRAM_COUNT;
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo) / 2u;
        uint16_t value = g_rastanFixedCallbackProgram[mid].pc;
        if (value < pc)
            lo = mid + 1u;
        else
            hi = mid;
    }
    if (lo < RAST_FIXED_CALLBACK_PROGRAM_COUNT &&
        g_rastanFixedCallbackProgram[lo].pc == pc)
        return &g_rastanFixedCallbackProgram[lo];
    return NULL;
}

static void set_nz(RastanFixedCallbackCpu *cpu, uint16_t value)
{
    cpu->z = (value == 0u);
    cpu->n = (value & 0x8000u) != 0u;
}

static uint16_t read16(const RastanFixedCallbackServices *s, uint32_t a)
{
    return s->read16(a & 0xFFFFFFu, s->memoryUser);
}

static void write16(const RastanFixedCallbackServices *s, uint32_t a, uint16_t v)
{
    s->write16(a & 0xFFFFFFu, v, s->memoryUser);
}

static uint32_t abs_addr(uint16_t address) { return 0x020000u | address; }
static uint32_t absx_addr(uint16_t address, uint16_t x)
{
    return 0x020000u | (uint16_t)(address + x);
}

static uint32_t absy_addr(uint16_t address, uint16_t y)
{
    return 0x020000u | (uint16_t)(address + y);
}

static void push8(RastanFixedCallbackCpu *cpu, uint8_t v)
{
    cpu->stack[cpu->sp--] = v;
}

static uint8_t pop8(RastanFixedCallbackCpu *cpu)
{
    return cpu->stack[++cpu->sp];
}

static void push16(RastanFixedCallbackCpu *cpu, uint16_t v)
{
    push8(cpu, (uint8_t)(v >> 8));
    push8(cpu, (uint8_t)v);
}

static uint16_t pop16(RastanFixedCallbackCpu *cpu)
{
    uint16_t lo = pop8(cpu);
    uint16_t hi = pop8(cpu);
    return (uint16_t)(lo | (hi << 8));
}

static uint16_t stack_relative16(const RastanFixedCallbackCpu *cpu, uint8_t d)
{
    uint8_t loIndex = (uint8_t)(cpu->sp + d);
    uint8_t hiIndex = (uint8_t)(loIndex + 1u);
    return (uint16_t)(cpu->stack[loIndex] | ((uint16_t)cpu->stack[hiIndex] << 8));
}

static void cmp16(RastanFixedCallbackCpu *cpu, uint16_t lhs, uint16_t rhs)
{
    uint16_t r = (uint16_t)(lhs - rhs);
    cpu->c = lhs >= rhs;
    set_nz(cpu, r);
}

static void adc16(RastanFixedCallbackCpu *cpu, uint16_t rhs)
{
    uint32_t r = (uint32_t)cpu->a + rhs + (cpu->c ? 1u : 0u);
    cpu->a = (uint16_t)r;
    cpu->c = r > 0xFFFFu;
    set_nz(cpu, cpu->a);
}

static void sbc16(RastanFixedCallbackCpu *cpu, uint16_t rhs)
{
    uint32_t borrow = cpu->c ? 0u : 1u;
    uint32_t sub = (uint32_t)rhs + borrow;
    uint32_t lhs = cpu->a;
    cpu->a = (uint16_t)(lhs - sub);
    cpu->c = lhs >= sub;
    set_nz(cpu, cpu->a);
}

static void retail_allocate(RastanFixedCallbackCpu *cpu,
                            const RastanFixedCallbackServices *s)
{
    static const uint16_t clearBases[] = {
        0x2B39,0x2BB1,0x2C29,0x2CA1,0x2D19,0x2D91,0x2E09,
        0x2F71,0x2FE9,0x3061,0x30D9,0x3151,0x31C9
    };
    uint16_t type = cpu->a;
    uint16_t posX = cpu->x;
    uint16_t posY = cpu->y;
    uint16_t active = read16(s, 0x00006Cu);
    uint16_t high = read16(s, 0x00006Au);
    uint16_t limit = (uint16_t)(high << 1);
    uint16_t x = 0;
    size_t i;

    write16(s, 0x00006Cu, (uint16_t)(active + 1u));
    while (x != limit)
    {
        if ((int16_t)read16(s, absx_addr(0x2AC1u, x)) < 0)
            break;
        x = (uint16_t)(x + 2u);
    }
    if (x == limit)
        write16(s, 0x00006Au, (uint16_t)(high + 1u));

    write16(s, absx_addr(0x2AC1u, x), type);
    write16(s, absx_addr(0x2E81u, x), posX);
    write16(s, absx_addr(0x2EF9u, x), posY);
    for (i = 0; i < sizeof(clearBases) / sizeof(clearBases[0]); ++i)
        write16(s, absx_addr(clearBases[i], x), 0u);

    cpu->x = x;
    cpu->a = posY; /* final PLA in retail $3807 */
    set_nz(cpu, cpu->a);
}

static void retail_forced_free(RastanFixedCallbackCpu *cpu,
                               const RastanFixedCallbackServices *s)
{
    uint16_t active;
    write16(s, absx_addr(0x2AC1u, cpu->x), cpu->a);
    active = (uint16_t)(read16(s, 0x00006Cu) - 1u);
    write16(s, 0x00006Cu, active);
    set_nz(cpu, active);
}

static bool retail_dodcbs_continue(const RastanFixedCallbackServices *s,
                                   uint32_t *steps)
{
    uint16_t cursor = read16(s, abs_addr(0x3293u));

    for (;;)
    {
        uint16_t type;
        uint16_t timer;
        uint16_t priority;

        /* $33F7 LDY $3293; $33FA DEY/DEY; $33FC BMI $3413. */
        if (*steps > RAST_FIXED_CALLBACK_MAX_STEPS - 4u)
            return false;
        *steps += 4u;
        cursor = (uint16_t)(cursor - 2u);
        if ((int16_t)cursor < 0)
            return true;

        /* $33FE TYX; $33FF DEC $2F71,X; $3402 LDX $2AC1,Y; $3405 BMI $33FA. */
        if (*steps > RAST_FIXED_CALLBACK_MAX_STEPS - 4u)
            return false;
        *steps += 4u;
        timer = read16(s, absx_addr(0x2F71u, cursor));
        write16(s, absx_addr(0x2F71u, cursor), (uint16_t)(timer - 1u));
        type = read16(s, absx_addr(0x2AC1u, cursor));
        if ((int16_t)type < 0)
            continue;

        /* $3407..$3410: save cursor, publish priority<<1, JMP ($3414,X). */
        if (*steps > RAST_FIXED_CALLBACK_MAX_STEPS - 5u)
            return false;
        *steps += 5u;
        write16(s, abs_addr(0x3293u), cursor);
        priority = read16(s, absx_addr(0x2B39u, cursor));
        s->dcbDispatch(cursor, type, (uint16_t)(priority << 1), s->dcbDispatchUser);

        /* Every ordinary handler/common tail resumes by reloading $3293. */
        cursor = read16(s, abs_addr(0x3293u));
    }
}

bool Rastan_FixedCallbackIsExecutable(uint16_t callbackAddress)
{
    size_t lo = 0, hi = RAST_FIXED_CALLBACK_ENTRY_COUNT;
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo) / 2u;
        if (g_rastanFixedCallbackEntries[mid] < callbackAddress)
            lo = mid + 1u;
        else
            hi = mid;
    }
    return lo < RAST_FIXED_CALLBACK_ENTRY_COUNT &&
           g_rastanFixedCallbackEntries[lo] == callbackAddress;
}

size_t Rastan_FixedCallbackExecutableCount(void)
{
    return RAST_FIXED_CALLBACK_ENTRY_COUNT;
}

uint16_t Rastan_FixedCallbackExecutableAt(size_t index)
{
    if (index >= RAST_FIXED_CALLBACK_ENTRY_COUNT)
        return 0xFFFFu;
    return g_rastanFixedCallbackEntries[index];
}

RastanFixedCallbackExecResult Rastan_FixedCallbackExecute(
    uint16_t callbackAddress,
    const RastanFixedCallbackServices *services)
{
    RastanFixedCallbackExecResult out;
    RastanFixedCallbackCpu cpu;
    uint16_t pc = callbackAddress;
    uint32_t steps = 0;

    memset(&out, 0, sizeof(out));
    out.callbackAddress = callbackAddress;
    out.status = RAST_FIXED_CALLBACK_EXEC_UNKNOWN_CALLBACK;
    if (!Rastan_FixedCallbackIsExecutable(callbackAddress))
        return out;
    if (services == NULL || services->read16 == NULL || services->write16 == NULL ||
        services->rng == NULL) {
        out.status = RAST_FIXED_CALLBACK_EXEC_MISSING_SERVICE;
        return out;
    }
    /*
     * Pass313: $4A13/$4A68 execute authored writes before their terminal
     * JMP $33F7.  The typed DODCBS continuation is therefore a mandatory
     * preflight service for these two callbacks: reject before any callback
     * side effect rather than exposing the historical host tail result.
     */
    if ((callbackAddress == 0x4A13u || callbackAddress == 0x4A68u) &&
        services->dcbDispatch == NULL) {
        out.status = RAST_FIXED_CALLBACK_EXEC_MISSING_SERVICE;
        return out;
    }

    memset(&cpu, 0, sizeof(cpu));
    cpu.sp = 0xFFu;
    cpu.c = false;

    while (steps++ < RAST_FIXED_CALLBACK_MAX_STEPS)
    {
        const RastanFixedCallbackInsn *in = find_insn(pc);
        uint16_t v, r;
        if (in == NULL)
        {
            out.status = RAST_FIXED_CALLBACK_EXEC_BAD_PROGRAM;
            break;
        }

        switch ((RastanFixedCallbackInsnKind)in->kind)
        {
        case RAST_FCBI_LDA_IMMM:
            cpu.a = (uint16_t)in->operand;
            set_nz(&cpu, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_LDX_IMMX:
            cpu.x = (uint16_t)in->operand;
            set_nz(&cpu, cpu.x);
            pc = in->nextPc;
            break;
        case RAST_FCBI_LDY_IMMX:
            cpu.y = (uint16_t)in->operand;
            set_nz(&cpu, cpu.y);
            pc = in->nextPc;
            break;
        case RAST_FCBI_LDA_ABS:
            cpu.a = read16(services, abs_addr((uint16_t)in->operand));
            set_nz(&cpu, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_LDA_ABSX:
            cpu.a = read16(services, absx_addr((uint16_t)in->operand, cpu.x));
            set_nz(&cpu, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_LDA_LONGX:
            cpu.a = read16(services, (in->operand + cpu.x) & 0xFFFFFFu);
            set_nz(&cpu, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_LDA_SR:
            cpu.a = stack_relative16(&cpu, (uint8_t)in->operand);
            set_nz(&cpu, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_LDX_ABS:
            cpu.x = read16(services, abs_addr((uint16_t)in->operand));
            set_nz(&cpu, cpu.x);
            pc = in->nextPc;
            break;
        case RAST_FCBI_LDX_ABSY:
            cpu.x = read16(services, absy_addr((uint16_t)in->operand, cpu.y));
            set_nz(&cpu, cpu.x);
            pc = in->nextPc;
            break;
        case RAST_FCBI_LDX_DP:
            cpu.x = read16(services, (uint16_t)in->operand);
            set_nz(&cpu, cpu.x);
            pc = in->nextPc;
            break;
        case RAST_FCBI_LDY_ABS:
            cpu.y = read16(services, abs_addr((uint16_t)in->operand));
            set_nz(&cpu, cpu.y);
            pc = in->nextPc;
            break;
        case RAST_FCBI_LDY_DP:
            cpu.y = read16(services, (uint16_t)in->operand);
            set_nz(&cpu, cpu.y);
            pc = in->nextPc;
            break;

        case RAST_FCBI_STA_ABS:
            write16(services, abs_addr((uint16_t)in->operand), cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_STA_ABSX:
            write16(services, absx_addr((uint16_t)in->operand, cpu.x), cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_STA_ABSY:
            write16(services, absy_addr((uint16_t)in->operand, cpu.y), cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_STA_LONG:
            write16(services, in->operand, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_STA_LONGX:
            write16(services, (in->operand + cpu.x) & 0xFFFFFFu, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_STX_ABS:
            write16(services, abs_addr((uint16_t)in->operand), cpu.x);
            pc = in->nextPc;
            break;
        case RAST_FCBI_STX_DP:
            write16(services, (uint16_t)in->operand, cpu.x);
            pc = in->nextPc;
            break;
        case RAST_FCBI_STY_ABS:
            write16(services, abs_addr((uint16_t)in->operand), cpu.y);
            pc = in->nextPc;
            break;
        case RAST_FCBI_STY_DP:
            write16(services, (uint16_t)in->operand, cpu.y);
            pc = in->nextPc;
            break;
        case RAST_FCBI_STZ_ABS:
            write16(services, abs_addr((uint16_t)in->operand), 0u);
            pc = in->nextPc;
            break;
        case RAST_FCBI_STZ_ABSX:
            write16(services, absx_addr((uint16_t)in->operand, cpu.x), 0u);
            pc = in->nextPc;
            break;

        case RAST_FCBI_AND_IMMM:
            cpu.a = (uint16_t)(cpu.a & (uint16_t)in->operand);
            set_nz(&cpu, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_ORA_IMMM:
            cpu.a = (uint16_t)(cpu.a | (uint16_t)in->operand);
            set_nz(&cpu, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_EOR_IMMM:
            cpu.a = (uint16_t)(cpu.a ^ (uint16_t)in->operand);
            set_nz(&cpu, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_ADC_IMMM:
            adc16(&cpu, (uint16_t)in->operand);
            pc = in->nextPc;
            break;
        case RAST_FCBI_SBC_IMMM:
            sbc16(&cpu, (uint16_t)in->operand);
            pc = in->nextPc;
            break;
        case RAST_FCBI_SBC_ABS:
            sbc16(&cpu, read16(services, abs_addr((uint16_t)in->operand)));
            pc = in->nextPc;
            break;
        case RAST_FCBI_CMP_IMMM:
            cmp16(&cpu, cpu.a, (uint16_t)in->operand);
            pc = in->nextPc;
            break;
        case RAST_FCBI_CMP_ABSX:
            cmp16(&cpu, cpu.a, read16(services, absx_addr((uint16_t)in->operand, cpu.x)));
            pc = in->nextPc;
            break;
        case RAST_FCBI_INC_IMPL:
            cpu.a = (uint16_t)(cpu.a + 1u);
            set_nz(&cpu, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_DEY_IMPL:
            cpu.y = (uint16_t)(cpu.y - 1u);
            set_nz(&cpu, cpu.y);
            pc = in->nextPc;
            break;
        case RAST_FCBI_DEC_DP:
            v = (uint16_t)(read16(services, (uint16_t)in->operand)-1u);
            write16(services, (uint16_t)in->operand, v);
            set_nz(&cpu, v);
            pc = in->nextPc;
            break;
        case RAST_FCBI_LSR_IMPL:
            cpu.c = (cpu.a & 1u) != 0u;
            cpu.a >>= 1;
            set_nz(&cpu, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_LSR_ABS:
            v = read16(services, abs_addr((uint16_t)in->operand));
            cpu.c = (v & 1u) != 0u;
            v >>= 1;
            write16(services, abs_addr((uint16_t)in->operand), v);
            set_nz(&cpu, v);
            pc = in->nextPc;
            break;
        case RAST_FCBI_TRB_ABS:
            v = read16(services, abs_addr((uint16_t)in->operand));
            cpu.z = (uint16_t)(cpu.a & v) == 0u;
            write16(services, abs_addr((uint16_t)in->operand), (uint16_t)(v & (uint16_t)~cpu.a));
            pc = in->nextPc;
            break;
        case RAST_FCBI_TSB_ABS:
            v = read16(services, abs_addr((uint16_t)in->operand));
            cpu.z = (uint16_t)(cpu.a & v) == 0u;
            write16(services, abs_addr((uint16_t)in->operand), (uint16_t)(v | cpu.a));
            pc = in->nextPc;
            break;

        case RAST_FCBI_SEC_IMPL:
            cpu.c = true;
            pc = in->nextPc;
            break;
        case RAST_FCBI_CLC_IMPL:
            cpu.c = false;
            pc = in->nextPc;
            break;
        case RAST_FCBI_TAX_IMPL:
            cpu.x = cpu.a;
            set_nz(&cpu, cpu.x);
            pc = in->nextPc;
            break;
        case RAST_FCBI_TAY_IMPL:
            cpu.y = cpu.a;
            set_nz(&cpu, cpu.y);
            pc = in->nextPc;
            break;
        case RAST_FCBI_TXA_IMPL:
            cpu.a = cpu.x;
            set_nz(&cpu, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_TYA_IMPL:
            cpu.a = cpu.y;
            set_nz(&cpu, cpu.a);
            pc = in->nextPc;
            break;

        case RAST_FCBI_PHA_IMPL:
            push16(&cpu, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_PHX_IMPL:
            push16(&cpu, cpu.x);
            pc = in->nextPc;
            break;
        case RAST_FCBI_PHY_IMPL:
            push16(&cpu, cpu.y);
            pc = in->nextPc;
            break;
        case RAST_FCBI_PLA_IMPL:
            cpu.a = pop16(&cpu);
            set_nz(&cpu, cpu.a);
            pc = in->nextPc;
            break;
        case RAST_FCBI_PLX_IMPL:
            cpu.x = pop16(&cpu);
            set_nz(&cpu, cpu.x);
            pc = in->nextPc;
            break;
        case RAST_FCBI_PLY_IMPL:
            cpu.y = pop16(&cpu);
            set_nz(&cpu, cpu.y);
            pc = in->nextPc;
            break;

        case RAST_FCBI_BCS_REL8:
            pc = cpu.c ? (uint16_t)in->operand:in->nextPc;
            break;
        case RAST_FCBI_BCC_REL8:
            pc = !cpu.c ? (uint16_t)in->operand:in->nextPc;
            break;
        case RAST_FCBI_BMI_REL8:
            pc = cpu.n ? (uint16_t)in->operand:in->nextPc;
            break;
        case RAST_FCBI_BPL_REL8:
            pc = !cpu.n ? (uint16_t)in->operand:in->nextPc;
            break;
        case RAST_FCBI_BEQ_REL8:
            pc = cpu.z ? (uint16_t)in->operand:in->nextPc;
            break;
        case RAST_FCBI_BRA_REL8:
            pc = (uint16_t)in->operand;
            break;

        case RAST_FCBI_JSR_ABS:
            r = (uint16_t)in->operand;
            if (r == 0x3807u)
            {
                retail_allocate(&cpu, services);
                pc = in->nextPc;
                break;
            }
            if (r == 0x60BAu)
            {
                retail_forced_free(&cpu, services);
                pc = in->nextPc;
                break;
            }
            if (r == 0xD107u)
            {
                cpu.a = services->rng(services->rngUser);
                pc = in->nextPc;
                break;
            }
            if (find_insn(r) == NULL || cpu.returnDepth >= RAST_FIXED_CALLBACK_CALL_DEPTH)
            {
                out.status = RAST_FIXED_CALLBACK_EXEC_BAD_PROGRAM;
                goto done;
            }
            cpu.returns[cpu.returnDepth++] = in->nextPc;
            pc = r;
            break;

        case RAST_FCBI_JMP_ABS:
            r = (uint16_t)in->operand;
            if (r == 0x33F7u)
            {
                if (!retail_dodcbs_continue(services, &steps))
                {
                    out.status = RAST_FIXED_CALLBACK_EXEC_STEP_LIMIT;
                    goto done;
                }
                out.status = RAST_FIXED_CALLBACK_EXEC_OK;
                goto done;
            }
            if (r == 0x60BAu)
            {
                retail_forced_free(&cpu, services);
                out.status = RAST_FIXED_CALLBACK_EXEC_OK;
                goto done;
            }
            if (find_insn(r) == NULL)
            {
                out.status = RAST_FIXED_CALLBACK_EXEC_BAD_PROGRAM;
                goto done;
            }
            pc = r;
            break;

        case RAST_FCBI_RTS_IMPL:
            if (cpu.returnDepth == 0u)
            {
                out.status = RAST_FIXED_CALLBACK_EXEC_OK;
                goto done;
            }
            pc = cpu.returns[--cpu.returnDepth];
            break;

        default:
            out.status = RAST_FIXED_CALLBACK_EXEC_BAD_PROGRAM;
            goto done;
        }
    }
    if (steps >= RAST_FIXED_CALLBACK_MAX_STEPS)
        out.status = RAST_FIXED_CALLBACK_EXEC_STEP_LIMIT;

done:
    out.finalA = cpu.a;
    out.finalX = cpu.x;
    out.finalY = cpu.y;
    out.executedInstructions = steps;
    return out;
}
