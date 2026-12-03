/* 해석기 측정용 벤치마크(PERF_PLAN.md W2). 장치 없이 mmo 도구로 돌려 해석기 비용만 본다.
 * 라이브러리 없이 돈다: Main이 데이터 스택($254)을 잡고 main을 부른 뒤 TRAP 0으로 멈춘다.
 * 종류는 빌드할 때 KIND로 고른다(1 alu, 2 mem, 3 call, 4 branch). bench/build.sh가 네 개를 만든다. */

#define N 2000000

volatile unsigned long sink;

__asm__(".text\n"
        ".global Main\n"
        "Main:\n"
        "\tSETH $254,#3fff\n"  /* 데이터 세그먼트 끝 쪽을 스택으로 */
        "\tPUSHJ $0,main\n"
        "\tTRAP 0,0,0\n");

#if KIND == 1
/* 레지스터 정수 연산(ADD, MUL, XOR, SL/SR) */
static void run(void)
{
    unsigned long a = 1, b = 3, c = 7;
    for (long i = 0; i < N; i++) {
        a = a * 5 + b;
        b ^= a >> 3;
        c += (a << 2) - b;
    }
    sink = a + b + c;
}
#elif KIND == 2
/* 배열 load/store(LDO, STO, LDB, STB) */
static unsigned long words[4096];
static unsigned char bytes[4096];
static void run(void)
{
    for (long i = 0; i < N; i++) {
        long k = i & 4095;
        words[k] = words[(k + 1) & 4095] + i;
        bytes[k] = (unsigned char)(bytes[(k + 7) & 4095] + 1);
    }
    sink = words[17] + bytes[99];
}
#elif KIND == 3
/* 함수 호출(PUSHJ, POP, 레지스터 스택) */
__attribute__((noinline)) static unsigned long leaf(unsigned long x, unsigned long y)
{
    return x * 3 + y;
}
__attribute__((noinline)) static unsigned long mid(unsigned long x)
{
    return leaf(x, x + 1) + leaf(x + 2, x);
}
static void run(void)
{
    unsigned long s = 0;
    for (long i = 0; i < N / 2; i++)
        s += mid(i);
    sink = s;
}
#elif KIND == 4
/* 예측하기 어려운 분기(BZ, BN, PBP) */
static void run(void)
{
    unsigned long x = 12345, s = 0;
    for (long i = 0; i < N; i++) {
        x = x * 6364136223846793005UL + 1442695040888963407UL;
        if (x >> 63)
            s += 3;
        else if ((x >> 62) & 1)
            s -= 1;
        else
            s ^= x;
    }
    sink = s;
}
#else
#error "KIND는 1~4"
#endif

int main(void)
{
    run();
    return 0;
}
