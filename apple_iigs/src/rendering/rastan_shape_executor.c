/*
 CeimGS - Shape execution

 Execute reconstructed shape drawing operations against logical screen and stack memory.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_shape_executor.h"

#include <string.h>

typedef struct ExecCpu
{
    uint16_t a;
    uint16_t x;
    uint16_t d;
    uint16_t sp;
    uint32_t pc;
    bool carry;
} ExecCpu;

static bool valid_memory(const RastanShapeExecMemory *m)
{
    return m != NULL
        && m->screen != NULL && m->screenSize >= RAST_SHAPE_SCREEN_BYTES
        && m->stack != NULL && m->stackSize >= RAST_SHAPE_STACK_BYTES;
}

static bool code_read8(const RastanShapeCodeBuffer *code, uint32_t address, uint8_t *out)
{
    uint32_t delta;
    if (code == NULL || code->bytes == NULL || out == NULL || address < code->baseAddress)
        return false;
    delta = address - code->baseAddress;
    if ((size_t)delta >= code->capacity)
        return false;
    *out = code->bytes[delta];
    return true;
}

static bool code_read16(const RastanShapeCodeBuffer *code, uint32_t address, uint16_t *out)
{
    uint8_t lo, hi;
    if (!code_read8(code, address, &lo) || !code_read8(code, address + 1u, &hi))
        return false;
    *out = (uint16_t)((uint16_t)lo | ((uint16_t)hi << 8));
    return true;
}

static bool code_read24(const RastanShapeCodeBuffer *code, uint32_t address, uint32_t *out)
{
    uint8_t b0, b1, b2;
    if (!code_read8(code, address, &b0)
        || !code_read8(code, address + 1u, &b1)
        || !code_read8(code, address + 2u, &b2))
        return false;
    *out = (uint32_t)b0 | ((uint32_t)b1 << 8) | ((uint32_t)b2 << 16);
    return true;
}

static uint16_t screen_read16(const RastanShapeExecMemory *m, uint16_t address)
{
    uint16_t next = (uint16_t)(address + 1u);
    return (uint16_t)((uint16_t)m->screen[address]
        | ((uint16_t)m->screen[next] << 8));
}

static void screen_write16(RastanShapeExecMemory *m, uint16_t address, uint16_t value)
{
    uint16_t next = (uint16_t)(address + 1u);
    m->screen[address] = (uint8_t)value;
    m->screen[next] = (uint8_t)(value >> 8);
}

static void push8(RastanShapeExecMemory *m, ExecCpu *cpu, uint8_t value)
{
    m->stack[cpu->sp] = value;
    cpu->sp = (uint16_t)(cpu->sp - 1u);
}

static uint8_t pop8(const RastanShapeExecMemory *m, ExecCpu *cpu)
{
    cpu->sp = (uint16_t)(cpu->sp + 1u);
    return m->stack[cpu->sp];
}

static void push16(RastanShapeExecMemory *m, ExecCpu *cpu, uint16_t value)
{
    push8(m, cpu, (uint8_t)(value >> 8));
    push8(m, cpu, (uint8_t)value);
}

static uint16_t pop16(const RastanShapeExecMemory *m, ExecCpu *cpu)
{
    uint8_t lo = pop8(m, cpu);
    uint8_t hi = pop8(m, cpu);
    return (uint16_t)((uint16_t)lo | ((uint16_t)hi << 8));
}

static void adc16(ExecCpu *cpu, uint16_t operand)
{
    uint32_t sum = (uint32_t)cpu->a + (uint32_t)operand + (cpu->carry ? 1u : 0u);
    cpu->a = (uint16_t)sum;
    cpu->carry = sum > 0xFFFFu;
}

static void sbc16(ExecCpu *cpu, uint16_t operand)
{
    uint32_t rhs = (uint32_t)operand + (cpu->carry ? 0u : 1u);
    uint32_t lhs = (uint32_t)cpu->a;
    cpu->a = (uint16_t)(lhs - rhs);
    cpu->carry = lhs >= rhs;
}

static uint32_t do_rtl(const RastanShapeExecMemory *m, ExecCpu *cpu)
{
    uint16_t raw = pop16(m, cpu);
    uint8_t bank = pop8(m, cpu);
    return (((uint32_t)bank << 16) | (uint16_t)(raw + 1u)) & 0xFFFFFFu;
}

static RastanShapeExecStatus step_generated(
    const RastanShapeCodeBuffer *code,
    RastanShapeExecMemory *memory,
    ExecCpu *cpu,
    uint16_t rawScreenOffset2A31,
    bool restoreMode,
    bool *done,
    uint32_t *screenWrites,
    uint32_t *savedWords,
    uint32_t *restoredWords,
    uint32_t *bankJumps)
{
    uint8_t op, dp;
    uint16_t imm, ea;
    uint32_t target;

    *done = false;
    if (!code_read8(code, cpu->pc, &op))
        return RAST_SHAPE_EXEC_CODE_RANGE;

    switch (op)
    {
    case 0x69u: /* ADC #imm16 */
        if (!code_read16(code, cpu->pc + 1u, &imm))
            return RAST_SHAPE_EXEC_CODE_RANGE;
        adc16(cpu, imm);
        cpu->pc += 3u;
        break;
    case 0x5Bu: /* TCD */
        cpu->d = cpu->a; cpu->pc += 1u; break;
    case 0x18u: /* CLC */
        cpu->carry = false; cpu->pc += 1u; break;
    case 0x38u: /* SEC */
        cpu->carry = true; cpu->pc += 1u; break;
    case 0x7Bu: /* TDC */
        cpu->a = cpu->d; cpu->pc += 1u; break;
    case 0xA9u: /* LDA #imm16 */
        if (!code_read16(code, cpu->pc + 1u, &cpu->a))
            return RAST_SHAPE_EXEC_CODE_RANGE;
        cpu->pc += 3u;
        break;
    case 0xA5u: /* LDA dp */
        if (!code_read8(code, cpu->pc + 1u, &dp))
            return RAST_SHAPE_EXEC_CODE_RANGE;
        ea = (uint16_t)(cpu->d + dp);
        cpu->a = screen_read16(memory, ea);
        cpu->pc += 2u;
        break;
    case 0x85u: /* STA dp */
        if (!code_read8(code, cpu->pc + 1u, &dp))
            return RAST_SHAPE_EXEC_CODE_RANGE;
        ea = (uint16_t)(cpu->d + dp);
        screen_write16(memory, ea, cpu->a);
        ++*screenWrites;
        cpu->pc += 2u;
        break;
    case 0x86u: /* STX dp -- restore grammar only */
        if (!restoreMode)
            return RAST_SHAPE_EXEC_BAD_OPCODE;
        if (!code_read8(code, cpu->pc + 1u, &dp))
            return RAST_SHAPE_EXEC_CODE_RANGE;
        ea = (uint16_t)(cpu->d + dp);
        screen_write16(memory, ea, cpu->x);
        ++*screenWrites;
        ++*restoredWords;
        cpu->pc += 2u;
        break;
    case 0x64u: /* STZ dp */
        if (!code_read8(code, cpu->pc + 1u, &dp))
            return RAST_SHAPE_EXEC_CODE_RANGE;
        ea = (uint16_t)(cpu->d + dp);
        screen_write16(memory, ea, 0u);
        ++*screenWrites;
        cpu->pc += 2u;
        break;
    case 0x29u: /* AND #imm16 */
        if (!code_read16(code, cpu->pc + 1u, &imm))
            return RAST_SHAPE_EXEC_CODE_RANGE;
        cpu->a = (uint16_t)(cpu->a & imm);
        cpu->pc += 3u;
        break;
    case 0x09u: /* ORA #imm16 */
        if (!code_read16(code, cpu->pc + 1u, &imm))
            return RAST_SHAPE_EXEC_CODE_RANGE;
        cpu->a = (uint16_t)(cpu->a | imm);
        cpu->pc += 3u;
        break;
    case 0xD4u: /* PEI dp */
        if (restoreMode)
            return RAST_SHAPE_EXEC_BAD_OPCODE;
        if (!code_read8(code, cpu->pc + 1u, &dp))
            return RAST_SHAPE_EXEC_CODE_RANGE;
        ea = (uint16_t)(cpu->d + dp);
        push16(memory, cpu, screen_read16(memory, ea));
        ++*savedWords;
        cpu->pc += 2u;
        break;
    case 0x48u: /* PHA */
        if (restoreMode)
            return RAST_SHAPE_EXEC_BAD_OPCODE;
        push16(memory, cpu, cpu->a);
        ++*savedWords;
        cpu->pc += 1u;
        break;
    case 0x0Bu: /* PHD */
        if (restoreMode)
            return RAST_SHAPE_EXEC_BAD_OPCODE;
        push16(memory, cpu, cpu->d);
        cpu->pc += 1u;
        break;
    case 0x4Bu: /* PHK */
        if (restoreMode)
            return RAST_SHAPE_EXEC_BAD_OPCODE;
        push8(memory, cpu, (uint8_t)(cpu->pc >> 16));
        cpu->pc += 1u;
        break;
    case 0xF4u: /* PEA imm16 */
        if (restoreMode)
            return RAST_SHAPE_EXEC_BAD_OPCODE;
        if (!code_read16(code, cpu->pc + 1u, &imm))
            return RAST_SHAPE_EXEC_CODE_RANGE;
        push16(memory, cpu, imm);
        cpu->pc += 3u;
        break;
    case 0x68u: /* PLA -- restore grammar only */
        if (!restoreMode)
            return RAST_SHAPE_EXEC_BAD_OPCODE;
        cpu->a = pop16(memory, cpu);
        cpu->pc += 1u;
        break;
    case 0xFAu: /* PLX -- restore grammar only */
        if (!restoreMode)
            return RAST_SHAPE_EXEC_BAD_OPCODE;
        cpu->x = pop16(memory, cpu);
        cpu->pc += 1u;
        break;
    case 0x6Fu: /* ADC long $02:2A31 -- restore grammar only */
        if (!restoreMode)
            return RAST_SHAPE_EXEC_BAD_OPCODE;
        if (!code_read24(code, cpu->pc + 1u, &target))
            return RAST_SHAPE_EXEC_CODE_RANGE;
        if (target != 0x022A31u)
            return RAST_SHAPE_EXEC_BAD_CONTROL_FLOW;
        adc16(cpu, rawScreenOffset2A31);
        cpu->pc += 4u;
        break;
    case 0xE9u: /* SBC #imm16 -- restore grammar only */
        if (!restoreMode)
            return RAST_SHAPE_EXEC_BAD_OPCODE;
        if (!code_read16(code, cpu->pc + 1u, &imm))
            return RAST_SHAPE_EXEC_CODE_RANGE;
        sbc16(cpu, imm);
        cpu->pc += 3u;
        break;
    case 0x5Cu: /* JML */
        if (!code_read24(code, cpu->pc + 1u, &target))
            return RAST_SHAPE_EXEC_CODE_RANGE;
        if (!restoreMode && target == RAST_SHAPE_EXEC_CONT_LONG)
        {
            cpu->pc = target;
            *done = true;
            break;
        }
        /* Compiler bank-boundary jumps are exactly $nn:0000 to the next bank. */
        if ((target & 0xFFFFu) != 0u || ((target >> 16) & 0xFFu) == ((cpu->pc >> 16) & 0xFFu))
            return RAST_SHAPE_EXEC_BAD_CONTROL_FLOW;
        cpu->pc = target;
        ++*bankJumps;
        break;
    case 0x6Bu: /* RTL -- generated restore entries only */
        if (!restoreMode)
            return RAST_SHAPE_EXEC_BAD_OPCODE;
        target = do_rtl(memory, cpu);
        cpu->pc = target;
        *done = true;
        break;
    default:
        return RAST_SHAPE_EXEC_BAD_OPCODE;
    }

    return RAST_SHAPE_EXEC_OK;
}

bool Rastan_ShapeResolveCompiledCode(
    const RastanShapeInitTables *tables,
    uint16_t compiledShapeToken,
    uint32_t *codeAddressOut)
{
    uint16_t index;
    bool right;
    if (tables == NULL || codeAddressOut == NULL)
        return false;
    right = (compiledShapeToken & 0x8000u) != 0u;
    index = (uint16_t)(compiledShapeToken & 0x7FFFu);
    if (index >= tables->shapeCount || index >= RAST_SHAPE_TABLE_CAPACITY)
        return false;
    if (right)
    {
        if (tables->rightValid[index] == 0u)
            return false;
        *codeAddressOut = tables->rightCode[index] & 0xFFFFFFu;
    }
    else
    {
        if (tables->leftValid[index] == 0u)
            return false;
        *codeAddressOut = tables->leftCode[index] & 0xFFFFFFu;
    }
    return true;
}

RastanShapeExecStatus Rastan_ShapeExecuteGenerated(
    const RastanShapeCodeBuffer *code,
    uint32_t codeAddress,
    uint16_t screenAddress,
    uint16_t callerCpuSp,
    RastanRestoreStackState *restoreState,
    RastanShapeExecMemory *memory,
    RastanShapeExecResult *resultOut)
{
    ExecCpu cpu;
    RastanShapeExecResult r;
    uint32_t steps = 0u, writes = 0u, saved = 0u, restored = 0u, jumps = 0u;
    bool done = false;
    RastanShapeExecStatus st;

    if (code == NULL || restoreState == NULL || !valid_memory(memory))
        return RAST_SHAPE_EXEC_BAD_ARGUMENT;

    memset(&r, 0, sizeof(r));
    memset(&cpu, 0, sizeof(cpu));
    r.callerCpuSp = callerCpuSp;
    r.generatedCodeAddress = codeAddress & 0xFFFFFFu;
    r.generatedStartSp = Rastan_RestoreGeneratedBegin(restoreState, callerCpuSp);
    cpu.sp = r.generatedStartSp;
    cpu.a = screenAddress; /* $EC96 CLC ... TYA before generated JML. */
    cpu.carry = false;
    cpu.pc = codeAddress & 0xFFFFFFu;

    while (!done)
    {
        if (steps >= RAST_SHAPE_EXEC_STEP_LIMIT)
            return RAST_SHAPE_EXEC_STEP_LIMIT_REACHED;
        st = step_generated(code, memory, &cpu, 0u, false, &done,
                            &writes, &saved, &restored, &jumps);
        if (st != RAST_SHAPE_EXEC_OK)
            return st;
        ++steps;
    }

    if (cpu.pc != RAST_SHAPE_EXEC_CONT_LONG)
        return RAST_SHAPE_EXEC_BAD_CONTROL_FLOW;

    Rastan_RestoreGeneratedEnd(restoreState, cpu.sp);
    r.generatedEndSp = cpu.sp;
    r.instructionCount = steps;
    r.screenWriteCount = writes;
    r.savedWordCount = saved;
    r.bankJumpCount = jumps;
    if (resultOut != NULL)
        *resultOut = r;
    return RAST_SHAPE_EXEC_OK;
}

RastanShapeExecStatus Rastan_ShapeRestoreGeneratedOne(
    const RastanShapeCodeBuffer *code,
    uint16_t rawScreenOffset2A31,
    uint32_t landingAddress,
    uint16_t threadSpAfterLanding,
    RastanShapeExecMemory *memory,
    RastanShapeRestoreOneResult *resultOut)
{
    ExecCpu cpu;
    RastanShapeRestoreOneResult r;
    uint32_t steps = 0u, writes = 0u, saved = 0u, restored = 0u, jumps = 0u;
    bool rtlDone = false;
    RastanShapeExecStatus st;

    if (code == NULL || !valid_memory(memory))
        return RAST_SHAPE_EXEC_BAD_ARGUMENT;
    if (landingAddress < code->baseAddress
        || (size_t)(landingAddress - code->baseAddress) >= code->capacity)
        return RAST_SHAPE_EXEC_BAD_CONTROL_FLOW;

    memset(&r, 0, sizeof(r));
    memset(&cpu, 0, sizeof(cpu));
    r.threadStartSp = threadSpAfterLanding;
    r.landingAddress = landingAddress & 0xFFFFFFu;
    cpu.sp = threadSpAfterLanding;
    cpu.pc = landingAddress & 0xFFFFFFu;
    cpu.carry = false;

    while (!rtlDone)
    {
        if (steps >= RAST_SHAPE_EXEC_STEP_LIMIT)
            return RAST_SHAPE_EXEC_STEP_LIMIT_REACHED;
        st = step_generated(code, memory, &cpu, rawScreenOffset2A31, true, &rtlDone,
                            &writes, &saved, &restored, &jumps);
        if (st != RAST_SHAPE_EXEC_OK)
            return st;
        ++steps;
    }

    r.threadEndSp = cpu.sp;
    r.nextLandingAddress = cpu.pc & 0xFFFFFFu;
    r.instructionCount = steps;
    r.screenWriteCount = writes;
    r.restoredWordCount = restored;
    r.bankJumpCount = jumps;
    if (resultOut != NULL)
        *resultOut = r;
    return RAST_SHAPE_EXEC_OK;
}

RastanShapeExecStatus Rastan_ShapeRestoreGenerated(
    const RastanShapeCodeBuffer *code,
    uint16_t rawScreenOffset2A31,
    uint16_t callerCpuSp,
    RastanRestoreStackState *restoreState,
    RastanShapeExecMemory *memory,
    RastanShapeRestoreResult *resultOut)
{
    ExecCpu cpu;
    RastanShapeRestoreResult r;
    uint32_t target;

    if (code == NULL || restoreState == NULL || !valid_memory(memory))
        return RAST_SHAPE_EXEC_BAD_ARGUMENT;

    memset(&r, 0, sizeof(r));
    memset(&cpu, 0, sizeof(cpu));
    r.callerCpuSp = callerCpuSp;
    r.threadStartSp = restoreState->restoreSp;
    r.resetRestoreSp = RAST_RESTORE_SENTINEL_SP;
    restoreState->scratchCpuSp = callerCpuSp;

    /* Exact $ECCD sentinel construction: S=$BEFF; PHK; PEA $ECE2 -> S=$BEFC. */
    cpu.sp = 0xBEFFu;
    push8(memory, &cpu, 0x03u);
    push16(memory, &cpu, RAST_RESTORE_SENTINEL_RAW_RETURN);
    if (cpu.sp != RAST_RESTORE_SENTINEL_SP)
        return RAST_SHAPE_EXEC_BAD_CONTROL_FLOW;

    cpu.sp = restoreState->restoreSp;
    target = do_rtl(memory, &cpu);
    while (target != RAST_SHAPE_RESTORE_SENTINEL_LONG)
    {
        RastanShapeRestoreOneResult one;
        RastanShapeExecStatus st = Rastan_ShapeRestoreGeneratedOne(
            code, rawScreenOffset2A31, target, cpu.sp, memory, &one);
        if (st != RAST_SHAPE_EXEC_OK)
            return st;
        ++r.restoreRecordCount;
        r.instructionCount += one.instructionCount;
        r.restoredWordCount += one.restoredWordCount;
        r.bankJumpCount += one.bankJumpCount;
        cpu.sp = one.threadEndSp;
        target = one.nextLandingAddress;
    }

    restoreState->restoreSp = RAST_RESTORE_SENTINEL_SP;
    if (resultOut != NULL)
        *resultOut = r;
    return RAST_SHAPE_EXEC_OK;
}
