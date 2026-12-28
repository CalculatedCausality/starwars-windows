#pragma once
/* Compile-only boundary for include/gte.h. No register storage or runtime. */
u32 rt_gte_read(unsigned);
u32 rt_gte_cread(unsigned);
void rt_gte_write(unsigned, u32);
void rt_gte_cwrite(unsigned, u32);
int rt_gte_lzc(s32);
u32 rt_gte_project(s32, s32, s32);
#define COMMAND(word) void rt_gte_n_##word(void)
COMMAND(0180001);
COMMAND(0280030);
COMMAND(1400006);
COMMAND(158002D);
COMMAND(168002E);
COMMAND(0780010);
COMMAND(0F8002A);
COMMAND(0680029);
COMMAND(0980011);
COMMAND(0A80428);
COMMAND(0A00428);
COMMAND(178000C);
COMMAND(170000C);
COMMAND(198003D);
COMMAND(190003D);
COMMAND(1A8003E);
COMMAND(0486012);
COMMAND(04A2012);
COMMAND(04AE012);
COMMAND(04BE012);
COMMAND(049E012);
COMMAND(04C6012);
COMMAND(04B6012);
COMMAND(04DE012);
COMMAND(04A6012);
#undef COMMAND
