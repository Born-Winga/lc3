#include "lc3.h"
int running = 1;
struct termios original_tio;

void restore_input_buffering()
{
    tcsetattr(STDIN_FILENO, TCSANOW, &original_tio);
}

void handle_interrupt(int signal)
{
    restore_input_buffering();
    printf("\n");
    exit(-2);
}

void disable_input_buffering()
{
    tcgetattr(STDIN_FILENO, &original_tio);
    struct termios new_tio = original_tio;
    new_tio.c_lflag &= ~(ICANON | ECHO);
    new_tio.c_iflag &= ~(IXON | ICRNL);
    new_tio.c_cc[VMIN] = 1;
    new_tio.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &new_tio);
    tcflush(STDIN_FILENO, TCIFLUSH);

    // Verify it was set
    struct termios verify;
    tcgetattr(STDIN_FILENO, &verify);
    fprintf(stderr, "ICANON disabled: %d\n", !(verify.c_lflag & ICANON));
    fprintf(stderr, "ECHO disabled: %d\n", !(verify.c_lflag & ECHO));
}

uint16_t check_key()
{
    struct pollfd fds[1];
    fds[0].fd = STDIN_FILENO;
    fds[0].events = POLLIN;
    int result = poll(fds, 1, 0);
    return result > 0 && (fds[0].revents & POLLIN);
}

uint16_t mem_read(uint16_t address)
{
    static char buffered_char = 0;
    static int has_char = 0;

    if (address == MR_KBSR)
    {
        if (!has_char)
        {
            // Check if new character available
            struct pollfd fds[1];
            fds[0].fd = STDIN_FILENO;
            fds[0].events = POLLIN;

            if (poll(fds, 1, 0) > 0)
            {
                if (read(STDIN_FILENO, &buffered_char, 1) > 0)
                {
                    has_char = 1;
                    memory[MR_KBDR] = (uint16_t)buffered_char;
                }
            }
        }
        memory[MR_KBSR] = has_char ? (1 << 15) : 0;
        if (has_char && address == MR_KBDR)
        {
            has_char = 0;
        }
    }
    return memory[address];
}

void mem_write(uint16_t address, uint16_t val)
{
    memory[address] = val;
}

uint16_t sign_extend(uint16_t x, int bit_count)
{
    if ((x >> (bit_count - 1)) & 1)
    {
        x |= (0xFFFF << bit_count);
    }
    return x;
}

void update_flags(uint16_t r)
{
    if (reg[r] == 0)
        reg[R_COND] = FL_ZRO;
    else if (reg[r] >> 15)
        reg[R_COND] = FL_NEG;
    else
        reg[R_COND] = FL_POS;
}

void op_add(uint16_t instr)
{
    uint16_t dr = (instr >> 9) & 0x7;
    uint16_t sr1 = (instr >> 6) & 0x7;

    if ((instr >> 5) & 0x1)
    {
        uint16_t imm5 = sign_extend(instr & 0x1F, 5);
        reg[dr] = reg[sr1] + imm5;
    }
    else
    {
        uint16_t sr2 = instr & 0x7;
        reg[dr] = reg[sr1] + reg[sr2];
    }

    update_flags(dr);
}

void op_and(uint16_t instr)
{
    uint16_t dr = (instr >> 9) & 0x7;
    uint16_t sr1 = (instr >> 6) & 0x7;

    if ((instr >> 5) & 0x1)
    {
        uint16_t imm5 = sign_extend(instr & 0x1F, 5);
        reg[dr] = reg[sr1] & imm5;
    }
    else
    {
        uint16_t sr2 = instr & 0x7;
        reg[dr] = reg[sr1] & reg[sr2];
    }

    update_flags(dr);
}

void op_not(uint16_t instr)
{
    uint16_t dr = (instr >> 9) & 0x7;
    uint16_t sr = (instr >> 6) & 0x7;

    reg[dr] = ~reg[sr];
    update_flags(dr);
}

void op_br(uint16_t instr)
{
    uint16_t cond = (instr >> 9) & 0x7;
    uint16_t offset = sign_extend(instr & 0x1FF, 9);

    if (cond & reg[R_COND])
        reg[R_PC] += offset;
}

void op_jmp(uint16_t instr)
{
    uint16_t base_r = (instr >> 6) & 0x7;
    reg[R_PC] = reg[base_r];
}

void op_jsr(uint16_t instr)
{
    reg[R_R7] = reg[R_PC];

    if ((instr >> 11) & 1)
    {
        uint16_t offset = sign_extend(instr & 0x7FF, 11);
        reg[R_PC] += offset;
    }
    else
    {
        uint16_t base_r = (instr >> 6) & 0x7;
        reg[R_PC] = reg[base_r];
    }
}

void op_ld(uint16_t instr)
{
    uint16_t dr = (instr >> 9) & 0x7;
    uint16_t offset = sign_extend(instr & 0x1FF, 9);

    reg[dr] = mem_read(reg[R_PC] + offset);
    update_flags(dr);
}

void op_ldi(uint16_t instr)
{
    uint16_t dr = (instr >> 9) & 0x7;
    uint16_t offset = sign_extend(instr & 0x1FF, 9);

    reg[dr] = mem_read(mem_read(reg[R_PC] + offset));
    update_flags(dr);
}

void op_ldr(uint16_t instr)
{
    uint16_t dr = (instr >> 9) & 0x7;
    uint16_t base_r = (instr >> 6) & 0x7;
    uint16_t offset = sign_extend(instr & 0x3F, 6);

    reg[dr] = mem_read(reg[base_r] + offset);
    update_flags(dr);
}

void op_lea(uint16_t instr)
{
    uint16_t dr = (instr >> 9) & 0x7;
    uint16_t offset = sign_extend(instr & 0x1FF, 9);

    reg[dr] = reg[R_PC] + offset;
    update_flags(dr);
}

void op_st(uint16_t instr)
{
    uint16_t sr = (instr >> 9) & 0x7;
    uint16_t offset = sign_extend(instr & 0x1FF, 9);

    mem_write(reg[R_PC] + offset, reg[sr]);
}

void op_sti(uint16_t instr)
{
    uint16_t sr = (instr >> 9) & 0x7;
    uint16_t offset = sign_extend(instr & 0x1FF, 9);

    mem_write(mem_read(reg[R_PC] + offset), reg[sr]);
}

void op_str(uint16_t instr)
{
    uint16_t sr = (instr >> 9) & 0x7;
    uint16_t base_r = (instr >> 6) & 0x7;
    uint16_t offset = sign_extend(instr & 0x3F, 6);

    mem_write(reg[base_r] + offset, reg[sr]);
}

void trap_getc()
{
    char c;
    tcflush(STDIN_FILENO, TCIFLUSH);
    ssize_t result = read(STDIN_FILENO, &c, 1);
    if (result > 0)
    {
        reg[R_R0] = (uint16_t)(c & 0xFF);
        update_flags(R_R0);
    }
}

void trap_in()
{
    printf("Enter a character: ");
    fflush(stdout);
    char c;
    ssize_t result = read(STDIN_FILENO, &c, 1);
    if (result > 0)
    {
        reg[R_R0] = (uint16_t)(c & 0xFF);
        putc((char)reg[R_R0], stdout);
        fflush(stdout);
        update_flags(R_R0);
    }
}

void trap_out()
{
    putc((char)reg[R_R0], stdout);
    fflush(stdout);
}

void trap_puts()
{
    uint16_t *c = memory + reg[R_R0];
    while (*c)
    {
        putc((char)(*c & 0xFF), stdout);
        c++;
    }
    fflush(stdout);
}

void trap_halt()
{
    puts("HALT");
    running = 0;
}

uint16_t swap16(uint16_t x)
{
    return (x << 8) | (x >> 8);
}

int read_image(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return 0;

    uint16_t origin;
    fread(&origin, sizeof(origin), 1, file);
    origin = swap16(origin);

    uint16_t *p = memory + origin;
    size_t count = fread(p, sizeof(uint16_t), MEMORY_MAX - origin, file);
    for (size_t i = 0; i < count; i++)
    {
        p[i] = swap16(p[i]);
    }
    fclose(file);
    return 1;
}

int main(int argc, char *argv[])
{
    signal(SIGINT, handle_interrupt);
    disable_input_buffering();
    if (argc < 2)
    {
        printf("usage: lc3 [image-file]...\n");
        exit(2);
    }

    for (int i = 1; i < argc; i++)
        if (!read_image(argv[i]))
        {
            printf("failed to load image: %s\n", argv[i]);
            exit(1);
        }

    reg[R_PC] = 0x3000;
    reg[R_COND] = FL_ZRO;

    while (running)
    {
        uint16_t instr = mem_read(reg[R_PC]++);

        uint16_t op = instr >> 12;
        switch (op)
        {
        case OP_ADD:
            op_add(instr);
            break;
        case OP_AND:
            op_and(instr);
            break;
        case OP_NOT:
            op_not(instr);
            break;
        case OP_BR:
            op_br(instr);
            break;
        case OP_JMP:
            op_jmp(instr);
            break;
        case OP_JSR:
            op_jsr(instr);
            break;
        case OP_LD:
            op_ld(instr);
            break;
        case OP_LDI:
            op_ldi(instr);
            break;
        case OP_LDR:
            op_ldr(instr);
            break;
        case OP_LEA:
            op_lea(instr);
            break;
        case OP_ST:
            op_st(instr);
            break;
        case OP_STI:
            op_sti(instr);
            break;
        case OP_STR:
            op_str(instr);
            break;
        case OP_TRAP:
            switch (instr & 0xFF)
            {
            case TRAP_GETC:
                trap_getc();
                break;
            case TRAP_OUT:
                trap_out();
                break;
            case TRAP_PUTS:
                trap_puts();
                break;
            case TRAP_IN:
                trap_in();
                break;
            case TRAP_HALT:
                trap_halt();
                break;
            default:
                fprintf(stderr, "Unknown trap: 0x%X\n", instr & 0xFF);
                break;
            }
            break;
        }
    }

    restore_input_buffering();
    return 0;
}