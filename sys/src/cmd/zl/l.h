#include	<u.h>
#include	<libc.h>
#include	<bio.h>
#include	"../zc/z.out.h"
#include	"../cc/compat.h"

#define	P		((Prog*)0)
#define	S		((Sym*)0)
#define	TNAME		(curtext?curtext->from.sym->name:noname)

typedef	struct	Adr	Adr;
typedef	struct	Prog	Prog;
typedef	struct	Sym	Sym;
typedef	struct	Auto	Auto;

struct	Adr
{
	union
	{
		long	u0offset;
		char	u0scon[8];
		Ieee	u0ieee;
	} u0;
	union
	{
		Auto*	u1autom;
		Sym*	u1sym;
	} u1;
	short	type;
	uchar	index;
	char	scale;
};

#define	offset	u0.u0offset
#define	scon	u0.u0scon
#define	ieee	u0.u0ieee

#define	autom	u1.u1autom
#define	sym	u1.u1sym

struct	Prog
{
	Adr	from;
	Adr	to;
	Prog	*forwd;
	Prog*	link;
	Prog*	pcond;
	long	pc;
	long	line;
	short	as;
	uchar	mark;
	uchar	back;
	uchar	size;
};
struct	Auto
{
	Sym*	asym;
	Auto*	link;
	long	aoffset;
	short	type;
};
struct	Sym
{
	char	*name;
	short	type;
	short	version;
	char	dupok;
	uchar	bank;
	ushort	file;
	long	value;
	long	sig;
	Sym*	link;
};

enum
{
	STEXT		= 1,
	SDATA,
	SBSS,
	SXREF,
	SFILE,
	SCONST,
	SRODATA,

	NHASH		= 10007,
	NHUNK		= 100000,
	MAXIO		= IOUNIT,
	MAXHIST		= 20,		/* limit of path elements for history symbols */
	STRINGSZ	= 200,
	Textbase	= 0x70,	/* sms: after the reset and interrupt vectors */
	Nbank	= 64,	/* sega mapper: 16K rom banks */
	Banksize	= 0x4000,
	Slot2	= 0x8000,	/* where a bank is seen */

	Frame		= 1<<0,		/* mark of a TEXT that sets up IX */
};

EXTERN union
{
	struct
	{
		char	obuf[MAXIO];			/* output buffer */
		uchar	ibuf[MAXIO];			/* input buffer */
	} u;
	char	dbuf[1];
} buf;

#define	cbuf	u.obuf
#define	xbuf	u.ibuf

#pragma	varargck	type	"A"	int
#pragma	varargck	type	"A"	uint
#pragma	varargck	type	"D"	Adr*
#pragma	varargck	type	"P"	Prog*
#pragma	varargck	type	"R"	int
#pragma	varargck	type	"R"	uint
#pragma	varargck	type	"S"	char*

#pragma	varargck	argpos	diag 1

EXTERN	long	HEADTYPE;
EXTERN	long	INITDAT;
EXTERN	long	INITTEXT;
EXTERN	char*	INITENTRY;		/* entry point */
EXTERN	Biobuf	bso;
EXTERN	long	bsssize;
EXTERN	int	cbc;
EXTERN	char*	cbp;
EXTERN	int	cout;
EXTERN	Auto*	curauto;
EXTERN	Auto*	curhist;
EXTERN	Prog*	curp;
EXTERN	Prog*	curtext;
EXTERN	Prog*	datap;
EXTERN	Prog*	edatap;
EXTERN	long	datsize;
EXTERN	long	rodat[Nbank];
EXTERN	long	rodatsize[Nbank];
EXTERN	int	curbank;
EXTERN	int	nbank;
EXTERN	char	debug[128];
EXTERN	Prog*	etextp;
EXTERN	Prog*	firstp;
EXTERN	Sym*	hash[NHASH];
EXTERN	Sym*	histfrog[MAXHIST];
EXTERN	int	histfrogp;
EXTERN	int	histgen;
EXTERN	char*	library[50];
EXTERN	char*	libraryobj[50];
EXTERN	int	libraryp;
EXTERN	int	xrefresolv;
EXTERN	uchar*	andptr;
EXTERN	uchar	and[64];
EXTERN	Prog*	lastp;
EXTERN	int	nerrors;
EXTERN	long	nsymbol;
EXTERN	char*	noname;
EXTERN	char*	outfile;
EXTERN	long	pc;
EXTERN	Prog*	textp;
EXTERN	long	textsize;
EXTERN	int	version;
EXTERN	Prog	zprg;

extern	char*	anames[];

int	Aconv(Fmt*);
int	Dconv(Fmt*);
int	Pconv(Fmt*);
int	Rconv(Fmt*);
int	Sconv(Fmt*);
void	addhist(long, int);
void	asmb(void);
void	asmins(Prog*);
long	atolwhex(char*);
void	cflush(void);
double	cputime(void);
void	datblk(long);
void	diag(char*, ...);
void	dodata(void);
void	doinit(void);
void	dostkoff(void);
void	errorexit(void);
void	follow(void);
void	histtoauto(void);
void	ldobj(int, long, char*);
void	loadlib(void);
void	listinit(void);
Sym*	lookup(char*, int);
void	main(int, char*[]);
void	mkfwd(void);
void	objfile(char*);
void	patch(void);
Prog*	prg(void);
int	relinv(int);
long	rnd(long, long);
char*	rtname(int);
void	span(void);
void	undef(void);
long	vaddr(Adr*);
void	xdefine(char*, int, long);
void	xfol(Prog*);
int	zaddr(uchar*, Adr*, Sym*[]);
void	addlib(char*);
void	collapsefrog(Sym*);
void	nopout(Prog*);
uchar*	readsome(int, uchar*, uchar*, uchar*, int);
Prog*	copyp(Prog*);
Prog*	brchain(Prog*);
Prog*	brloop(Prog*);
