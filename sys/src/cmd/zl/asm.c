#include	"l.h"

enum
{
	Romhdr	= 0x7ff0,	/* sega header, at the end of the first 32K */
	Romhdr16	= 0x3ff0,	/* or of the first 16K */
	Sdsc	= 0x10,	/* the sdsc header, before it */
};

static	uchar*	rom;
static	long	romsize;

static	void	vector(long, char*);
static	long	romhdr(long);

/* where pc of bank b is in the rom */
static long
romoff(int b, long pc)
{
	if(b == 0)
		return pc;
	return b*Banksize + pc - Slot2;
}

void
asmb(void)
{
	Prog *p;
	long v, n, pcs[Nbank];
	int a, b;
	uchar *op1;

	if(debug['v'])
		Bprint(&bso, "%5.2f asmb\n", cputime());
	Bflush(&bso);

	romsize = 0x10000;
	if(HEADTYPE != 0)
		romsize = nbank*Banksize;
	rom = mallocz(romsize, 1);
	if(rom == nil) {
		diag("out of memory");
		errorexit();
	}
	pcs[0] = INITTEXT;
	for(b = 1; b < Nbank; b++)
		pcs[b] = Slot2;
	b = 0;
	for(p = firstp; p != P; p = p->link) {
		if(p->as == ATEXT) {
			curtext = p;
			b = p->from.sym->bank;
		}
		pc = pcs[b];
		if(p->pc != pc) {
			diag("phase error %lux sb %lux\n%P", p->pc, pc, p);
			pc = p->pc;
		}
		asmins(p);
		a = andptr - and;
		if(debug['a']) {
			Bprint(&bso, "%.4lux ", pc);
			for(op1 = and; op1 < andptr; op1++)
				Bprint(&bso, "%.2ux", *op1);
			Bprint(&bso, "\t%P\n", p);
		}
		if(romoff(b, pc + a) > (b == 0? romsize: (b+1)*Banksize)) {
			diag("text too big");
			errorexit();
		}
		memmove(rom+romoff(b, pc), and, a);
		pcs[b] = pc + a;
	}
	n = rodat[0] + rodatsize[0] + datsize;
	if(n > romsize) {
		diag("data too big");
		errorexit();
	}
	datblk(rodat[0] + rodatsize[0]);

	v = INITTEXT;
	switch(HEADTYPE) {
	case 0:
		break;
	case 1:
	case 2:
		vector(0x00, INITENTRY);
		vector(0x38, "_intr");
		vector(0x66, "_nmi");
		v = 0;
		n = romhdr(n);
		break;
	default:
		diag("unknown header type %ld", HEADTYPE);
		errorexit();
	}
	if(write(cout, rom+v, n-v) != n-v) {
		diag("write error: %r");
		errorexit();
	}
}

/* a header from the program, in the read only data of the first banks */
static uchar*
romsym(char *name, long n)
{
	Sym *s;

	s = lookup(name, 0);
	if(s->type == 0 || s->type == SXREF)
		return nil;
	if(s->type != SRODATA || s->bank != 0 || s->value + n > rodatsize[0]) {
		diag("%s: not read only data of %ld bytes", name, n);
		return nil;
	}
	return rom + rodat[0] + s->value;
}

static int
bcd(int n)
{
	return n/10*16 + n%10;
}

/*
 * the sega header: TMR SEGA, the checksum of what is before,
 * the product code and version and the region and size,
 * from smsheader; then the sdsc header before it, from sdscheader.
 * end is where the program ends; the size of the rom is returned.
 */
static long
romhdr(long end)
{
	uchar *h, *p;
	long i, a;
	int sum;
	Tm *tm;

	h = romsym("smsheader", 4);
	a = Romhdr;
	if(h != nil && (h[3] & 0x0f) == 0x0b)
		a = Romhdr16;
	p = romsym("sdscheader", Sdsc);
	if(end > (p != nil? a-Sdsc: a)) {
		diag("rom too big: %lud", end);
		errorexit();
	}
	if(p != nil) {
		memmove(rom+a-Sdsc, p, Sdsc);
		p = rom+a-Sdsc;
		if(p[6] == 0 && p[7] == 0 && p[8] == 0 && p[9] == 0) {
			tm = localtime(time(0));
			p[6] = bcd(tm->mday);
			p[7] = bcd(tm->mon+1);
			p[8] = bcd((tm->year+1900)%100);
			p[9] = bcd((tm->year+1900)/100);
		}
	}
	memmove(rom+a, "TMR SEGA", 8);
	rom[a+8] = 0xff;
	rom[a+9] = 0xff;
	if(h != nil)
		memmove(rom+a+12, h, 4);
	else
		rom[a+15] = HEADTYPE == 2? 0x7c: 0x4c;	/* export or international, 32K */
	sum = 0;
	for(i = 0; i < a; i++)
		sum += rom[i];
	rom[a+10] = sum;
	rom[a+11] = sum>>8;
	if(a == Romhdr16)
		return 0x4000;
	return romsize;
}

/* JP s at a reset or interrupt address */
static void
vector(long a, char *name)
{
	Sym *s;

	s = lookup(name, 0);
	if(s->type != STEXT) {
		diag("undefined: %s", name);
		return;
	}
	if(s->bank != 0)
		diag("%s in bank %d", name, s->bank);
	rom[a] = 0xc3;
	rom[a+1] = s->value;
	rom[a+2] = s->value>>8;
}

void
datblk(long dat)
{
	Prog *p;
	long l, fl, n;
	int i, c;

	for(p = datap; p != P; p = p->link) {
		curp = p;
		l = p->from.sym->value + p->from.offset;
		c = p->from.scale;
		n = datsize;
		if(p->from.sym->type == SRODATA)
			n = rodatsize[p->from.sym->bank];
		if(l < 0 || l+c > n) {
			diag("initialize bounds\n%P", p);
			continue;
		}
		if(p->from.sym->type == SRODATA)
			l = romoff(p->from.sym->bank, l + rodat[p->from.sym->bank]);
		else
			l += dat;
		if(!p->from.sym->dupok)
			for(i=0; i<c; i++)
				if(rom[l+i]) {
					diag("multiple initialization\n%P", p);
					break;
				}
		switch(p->to.type) {
		case D_SCONST:
			memmove(rom+l, p->to.scon, c);
			break;
		case D_FCONST:
			diag("floating point data\n%P", p);
			break;
		default:
			fl = p->to.offset;
			if(p->to.type == D_ADDR) {
				if(p->to.index != D_STATIC && p->to.index != D_EXTERN)
					diag("DADDR type\n%P", p);
				fl = vaddr(&p->to);
			}
			for(i=0; i<c; i++)
				rom[l+i] = fl >> 8*i;
			break;
		}
	}
}

long
rnd(long v, long r)
{
	long c;

	if(r <= 0)
		return v;
	v += r - 1;
	c = v % r;
	if(c < 0)
		c += r;
	v -= c;
	return v;
}
