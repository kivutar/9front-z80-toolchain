#define nil		((void*)0)
typedef	unsigned short	ushort;
typedef	unsigned char	uchar;
typedef unsigned long	ulong;
typedef unsigned int	uint;
typedef signed char	schar;
typedef	long long	vlong;
typedef	unsigned long long uvlong;
typedef int		intptr;
typedef unsigned int	uintptr;
typedef unsigned int	usize;
typedef	ulong		Rune;
typedef unsigned char	u8int;
typedef unsigned short	u16int;
typedef unsigned long	u32int;
typedef unsigned long long u64int;
typedef signed char s8int;
typedef signed short s16int;
typedef signed long s32int;
typedef signed long long s64int;

typedef	char*	va_list;
#define va_start(list, start) list =\
	(sizeof(start) < 2?\
		(char*)((int*)&(start)+1):\
		(char*)(&(start)+1))
#define va_end(list)\
	USED(list)
#define va_arg(list, mode)\
	((sizeof(mode) == 1)?\
		((list += 2), (mode*)list)[-2]:\
		((list += sizeof(mode)), (mode*)list)[-1])
