#include	"l.h"

/*
 * a memory operand, once its address is set up:
 * (HL), (IX+d) or (IY+d), (nn), or (BC) and (DE) for A
 */
typedef	struct	Mem	Mem;
struct	Mem
{
	int	kind;
	int	pre;	/* 0xdd or 0xfd for Mx */
	long	v;	/* displacement or address */
};

enum
{
	Mhl,
	Mx,
	Mabs,
	Mbc,
	Mde,
};

static	void	asmins1(Prog*);

void
span(void)
{
	Prog *p;
	long c[Nbank];
	int b, n, again;

	xdefine("etext", STEXT, 0L);
	for(p = firstp; p != P; p = p->link)
		if(p->to.type == D_BRANCH && p->pcond == P)
			p->pcond = p;
	n = 0;
	do {
		if(++n > 50) {
			print("span must be looping\n");
			errorexit();
		}
		if(debug['v'])
			Bprint(&bso, "%5.2f span %d\n", cputime(), n);
		Bflush(&bso);
		again = 0;
		c[0] = INITTEXT;
		for(b = 1; b < Nbank; b++)
			c[b] = Slot2;
		b = 0;
		for(p = firstp; p != P; p = p->link) {
			if(p->as == ATEXT) {
				curtext = p;
				b = p->from.sym->bank;
			}
			p->pc = c[b];
			asmins(p);
			if(andptr-and != p->size) {
				p->size = andptr-and;
				again = 1;
			}
			c[b] += p->size;
		}
	} while(again);
	/* the read only data ends the text of each bank */
	nbank = 2;
	for(b = 0; b < Nbank; b++) {
		rodat[b] = c[b];
		c[b] += rodatsize[b];
		if(b > 1 && c[b] > Slot2) {
			if(c[b] > Slot2+Banksize)
				diag("bank %d too big: %lud", b, c[b] - Slot2);
			nbank = b+1;
		}
	}
	textsize = c[0] - INITTEXT;
	if(INITDAT == -1)
		INITDAT = c[0];
	xdefine("etext", STEXT, c[0]);
	if(debug['v'])
		Bprint(&bso, "etext = %lux\n", c[0]);
	Bflush(&bso);
	for(p = textp; p != P; p = p->pcond)
		p->from.sym->value = p->pc;
}

void
xdefine(char *p, int t, long v)
{
	Sym *s;

	s = lookup(p, 0);
	if(s->type == 0 || s->type == SXREF) {
		s->type = t;
		s->value = v;
	}
	if(s->type == STEXT && s->value == 0)
		s->value = v;
}

long
vaddr(Adr *a)
{
	int t;
	long v;
	Sym *s;

	t = a->type;
	if(t == D_ADDR)
		t = a->index;
	v = a->offset;
	switch(t) {
	case D_STATIC:
	case D_EXTERN:
		s = a->sym;
		if(s == S)
			break;
		switch(s->type) {
		case STEXT:
		case SCONST:
			v += s->value;
			break;
		case SDATA:
		case SBSS:
			v += s->value + INITDAT;
			break;
		case SRODATA:
			v += s->value + rodat[s->bank];
			break;
		default:
			diag("undefined external: %s in %s", s->name, TNAME);
			s->type = SDATA;
		}
	}
	return v;
}

static void
op(int b)
{
	*andptr++ = b;
}

static void
op16(long v)
{
	op(v);
	op(v>>8);
}

static int
isr8(int t)
{
	return t >= D_A && t <= D_L;
}

static int
ispair(int t)
{
	return t == D_BC || t == D_DE || t == D_HL;
}

/* the z80 code of a byte register; a pair in a byte operation is its low byte */
static int
r8(int t)
{
	switch(t) {
	case D_B:	return 0;
	case D_C:
	case D_BC:	return 1;
	case D_D:	return 2;
	case D_E:
	case D_DE:	return 3;
	case D_H:	return 4;
	case D_L:
	case D_HL:	return 5;
	case D_A:	return 7;
	}
	diag("not a byte register: %R\n%P", t, curp);
	return 7;
}

static int
lo(int t)
{
	return r8(t);
}

static int
hi(int t)
{
	return r8(t)-1;
}

static int
isbyte(int t)
{
	return isr8(t) || ispair(t);
}

/* the code of a pair, with the prefix for IX and IY */
static int
rp(int t)
{
	switch(t) {
	case D_BC:	return 0;
	case D_DE:	return 1;
	case D_HL:	return 2;
	case D_SP:	return 3;
	case D_AF:	return 3;
	case D_IX:	op(0xdd); return 2;
	case D_IY:	op(0xfd); return 2;
	}
	diag("not a pair: %R\n%P", t, curp);
	return 2;
}

static int
isimm(Adr *a)
{
	if(a->type == D_CONST)
		return 1;
	if(a->type == D_ADDR)
		return a->index == D_EXTERN || a->index == D_STATIC;
	return 0;
}

static int
ismem(Adr *a)
{
	switch(a->type) {
	case D_EXTERN:
	case D_STATIC:
	case D_AUTO:
	case D_PARAM:
		return 1;
	}
	return a->type >= D_INDIR && a->type < D_SIZE;
}

/* offset from IX of a local, an argument or an outgoing argument */
static long
ixoff(Adr *a, int t)
{
	switch(t) {
	case D_AUTO:
		return a->offset;
	case D_PARAM:
		return a->offset + 4;
	}
	return a->offset - curtext->to.offset;
}

static void
push(int t)
{
	int c;

	c = rp(t);
	op(0xc5 + 16*c);
}

static void
pop(int t)
{
	int c;

	c = rp(t);
	op(0xc1 + 16*c);
}

static void
ldpn(int t, long v)
{
	int c;

	c = rp(t);
	op(0x01 + 16*c);
	op16(v);
}

/*
 * set up the address of a, a memory operand of w bytes.
 * HL, BC and DE with an offset, and locals out of
 * reach of IX, are reached through IY, which is
 * computed from IX, as SP may hold pushed registers.
 */
static void
mem(Adr *a, int w, Mem *m)
{
	int t;
	long v;

	t = a->type;
	m->pre = 0xdd;
	switch(t) {
	case D_EXTERN:
	case D_STATIC:
	case D_INDIR+D_NONE:
		m->kind = Mabs;
		m->v = vaddr(a);
		return;
	case D_AUTO:
	case D_PARAM:
	case D_INDIR+D_SP:
		v = ixoff(a, t);
		if(v >= -128 && v+w-1 <= 127) {
			m->kind = Mx;
			m->v = v;
			return;
		}
		push(D_IX);
		pop(D_IY);
		push(D_DE);
		ldpn(D_DE, v);
		op(0xfd); op(0x19);	/* ADD IY,DE */
		pop(D_DE);
		m->kind = Mx;
		m->pre = 0xfd;
		m->v = 0;
		return;
	case D_INDIR+D_IX:
	case D_INDIR+D_IY:
		if(a->offset < -128 || a->offset+w-1 > 127)
			diag("offset out of range\n%P", curp);
		m->kind = Mx;
		m->pre = t == D_INDIR+D_IX? 0xdd: 0xfd;
		m->v = a->offset;
		return;
	case D_INDIR+D_HL:
		if(a->offset == 0) {
			m->kind = Mhl;
			return;
		}
		break;
	case D_INDIR+D_BC:
	case D_INDIR+D_DE:
		if(a->offset == 0) {
			m->kind = t == D_INDIR+D_BC? Mbc: Mde;
			return;
		}
		break;
	default:
		diag("bad memory operand\n%P", curp);
		m->kind = Mhl;
		return;
	}
	if(a->offset < -128 || a->offset+w-1 > 127)
		diag("offset out of range\n%P", curp);
	op(0xc5 + 16*rp(t-D_INDIR));	/* PUSH rr */
	op(0xfd); op(0xe1);		/* POP IY */
	m->kind = Mx;
	m->pre = 0xfd;
	m->v = a->offset;
}

/* a memory operand as (IX+d) or (IY+d) */
static void
memx(Adr *a, int w, Mem *m)
{
	mem(a, w, m);
	switch(m->kind) {
	case Mabs:
		ldpn(D_IY, m->v);
		m->v = 0;
		break;
	case Mhl:
	case Mbc:
	case Mde:
		push(a->type - D_INDIR);
		pop(D_IY);
		m->v = a->offset;
		break;
	default:
		return;
	}
	m->kind = Mx;
	m->pre = 0xfd;
}

/* (HL), (BC) and (DE) of memory that is not A's */
static void
nota(Mem *m, Adr *a)
{
	if(m->kind == Mbc || m->kind == Mde) {
		op(m->kind == Mbc? 0xc5: 0xd5);
		op(0xfd); op(0xe1);
		m->kind = Mx;
		m->pre = 0xfd;
		m->v = a->offset;
	}
}

/* an instruction with a (HL) or (IX+d) operand: code is the (HL) form */
static void
memop(Mem *m, int code)
{
	if(m->kind == Mhl) {
		op(code);
		return;
	}
	op(m->pre);
	op(code);
	op(m->v);
}

/* LD r,mem */
static void
ldrm(int r, Adr *a, Mem *m)
{
	switch(m->kind) {
	case Mabs:
		op(0x3a); op16(m->v);	/* LD A,(nn) */
		if(r != 7)
			op(0x47 + 8*r);	/* LD r,A */
		return;
	case Mbc:
	case Mde:
		if(r == 7) {
			op(m->kind == Mbc? 0x0a: 0x1a);
			return;
		}
		nota(m, a);
	}
	memop(m, 0x46 + 8*r);
}

/* LD mem,r */
static void
ldmr(Adr *a, Mem *m, int r)
{
	switch(m->kind) {
	case Mabs:
		if(r != 7)
			op(0x78 + r);	/* LD A,r */
		op(0x32); op16(m->v);
		return;
	case Mbc:
	case Mde:
		if(r == 7) {
			op(m->kind == Mbc? 0x02: 0x12);
			return;
		}
		nota(m, a);
	}
	memop(m, 0x70 + r);
}

/* LD mem,n */
static void
ldmn(Adr *a, Mem *m, int n)
{
	switch(m->kind) {
	case Mabs:
	case Mbc:
	case Mde:
		op(0x3e); op(n);	/* LD A,n */
		ldmr(a, m, 7);
		return;
	}
	memop(m, 0x36);
	op(n);
}

static void
ldrr(int d, int s)
{
	if(d != s)
		op(0x40 + 8*d + s);
}

/* LD rr,nn */

static void
movb(Adr *f, Adr *t)
{
	Mem m;
	int d;

	if(t->type == D_I || t->type == D_R) {
		if(f->type != D_A)
			goto bad;
		op(0xed); op(t->type == D_I? 0x47: 0x4f);
		return;
	}
	if(f->type == D_I || f->type == D_R) {
		if(t->type != D_A)
			goto bad;
		op(0xed); op(f->type == D_I? 0x57: 0x5f);
		return;
	}
	if(isbyte(t->type)) {
		d = r8(t->type);
		if(isr8(f->type) && isr8(t->type))
			op(0x40 + 8*d + r8(f->type));
		else if(isbyte(f->type))
			ldrr(d, r8(f->type));
		else if(isimm(f)) {
			op(0x06 + 8*d);
			op(vaddr(f));
		} else if(ismem(f)) {
			mem(f, 1, &m);
			ldrm(d, f, &m);
		} else
			goto bad;
		return;
	}
	if(!ismem(t))
		goto bad;
	mem(t, 1, &m);
	if(isbyte(f->type))
		ldmr(t, &m, r8(f->type));
	else if(isimm(f))
		ldmn(t, &m, vaddr(f));
	else
		goto bad;
	return;
bad:
	diag("bad MOVB\n%P", curp);
}

/* A-path addition of a constant to a pair */
static void
addpn(int d, long v)
{
	op(0x78 + lo(d));		/* LD A,lo */
	op(0xc6); op(v);		/* ADD A,n */
	op(0x47 + 8*lo(d));		/* LD lo,A */
	op(0x78 + hi(d));		/* LD A,hi */
	op(0xce); op(v>>8);		/* ADC A,n */
	op(0x47 + 8*hi(d));		/* LD hi,A */
}

static int
isword(int t)
{
	return ispair(t) || t == D_SP || t == D_IX || t == D_IY;
}

/* MOVW into a register */
static void
movwr(Adr *f, int d)
{
	Mem m;
	int s;
	long v;

	s = f->type;
	if(isimm(f)) {
		ldpn(d, vaddr(f));
		return;
	}
	if(s == D_ADDR) {
		/* the address of a local */
		if(f->index != D_AUTO && f->index != D_PARAM && f->index != D_INDIR+D_SP || !ispair(d))
			goto bad;
		v = ixoff(f, f->index);
		push(D_IX);
		pop(d);
		if(v != 0)
			addpn(d, v);
		return;
	}
	if(s == d)
		return;
	if(ispair(s) && ispair(d)) {
		ldrr(hi(d), hi(s));
		ldrr(lo(d), lo(s));
		return;
	}
	if(d == D_SP && (s == D_HL || s == D_IX || s == D_IY)) {
		rp(s);
		op(0xf9);	/* LD SP,HL */
		return;
	}
	if(s == D_SP) {
		ldpn(D_IY, 0);
		op(0xfd); op(0x39);	/* ADD IY,SP */
		push(D_IY);
		pop(d);
		return;
	}
	if(isword(s)) {
		push(s);
		pop(d);
		return;
	}
	if(!ismem(f))
		goto bad;
	mem(f, 2, &m);
	switch(m.kind) {
	case Mabs:
		if(d == D_HL || d == D_IX || d == D_IY) {
			rp(d);
			op(0x2a);	/* LD HL,(nn) */
		} else {
			op(0xed);
			op(0x4b + 16*rp(d));
		}
		op16(m.v);
		return;
	case Mhl:
		if(d == D_HL) {
			op(0x7e);	/* LD A,(HL) */
			op(0x23);	/* INC HL */
			op(0x66);	/* LD H,(HL) */
			op(0x6f);	/* LD L,A */
			return;
		}
		if(!ispair(d))
			goto bad;
		op(0x46 + 8*lo(d));
		op(0x23);
		op(0x46 + 8*hi(d));
		op(0x2b);	/* DEC HL */
		return;
	case Mbc:
	case Mde:
		nota(&m, f);
	}
	if(!ispair(d))
		goto bad;
	memop(&m, 0x46 + 8*lo(d));
	m.v++;
	memop(&m, 0x46 + 8*hi(d));
	return;
bad:
	diag("bad MOVW\n%P", curp);
}

/* MOVW into memory */
static void
movwm(Adr *f, Adr *t)
{
	Mem m;
	int s;
	long v;

	s = f->type;
	if(isimm(f)) {
		v = vaddr(f);
		mem(t, 2, &m);
		switch(m.kind) {
		case Mhl:
			op(0x36); op(v);
			op(0x23);
			op(0x36); op(v>>8);
			op(0x2b);
			return;
		case Mbc:
		case Mde:
			nota(&m, t);
		}
		ldmn(t, &m, v);
		m.v++;
		ldmn(t, &m, v>>8);
		return;
	}
	if(!isword(s))
		goto bad;
	mem(t, 2, &m);
	switch(m.kind) {
	case Mabs:
		if(s == D_HL || s == D_IX || s == D_IY) {
			rp(s);
			op(0x22);	/* LD (nn),HL */
		} else {
			op(0xed);
			op(0x43 + 16*rp(s));
		}
		op16(m.v);
		return;
	case Mhl:
		if(s != D_HL) {
			if(!ispair(s))
				goto bad;
			op(0x70 + lo(s));
			op(0x23);
			op(0x70 + hi(s));
			op(0x2b);
			return;
		}
		push(D_HL);
		pop(D_IY);
		m.kind = Mx;
		m.pre = 0xfd;
		m.v = 0;
		break;
	case Mbc:
	case Mde:
		nota(&m, t);
	}
	if(!ispair(s))
		goto bad;
	memop(&m, 0x70 + lo(s));
	m.v++;
	memop(&m, 0x70 + hi(s));
	return;
bad:
	diag("bad MOVW\n%P", curp);
}

/* OP A,s; code: add adc sub sbc and xor or cp */
static void
alu8(int code, Adr *s)
{
	Mem m;

	if(isbyte(s->type)) {
		op(0x80 + 8*code + r8(s->type));
		return;
	}
	if(isimm(s)) {
		op(0xc6 + 8*code);
		op(vaddr(s));
		return;
	}
	if(!ismem(s)) {
		diag("bad operand\n%P", curp);
		return;
	}
	mem(s, 1, &m);
	switch(m.kind) {
	case Mabs:
		push(D_HL);
		ldpn(D_HL, m.v);
		op(0x86 + 8*code);
		pop(D_HL);
		return;
	case Mbc:
	case Mde:
		nota(&m, s);
	}
	memop(&m, 0x86 + 8*code);
}

/* the byte operations, through A */
static void
alub(int code, Adr *s, Adr *d)
{
	Mem m;

	if(d->type == D_A) {
		alu8(code, s);
		return;
	}
	if(isbyte(d->type)) {
		op(0x78 + r8(d->type));
		alu8(code, s);
		if(code != 7)
			op(0x47 + 8*r8(d->type));
		return;
	}
	if(!ismem(d) || ismem(s)) {
		diag("bad operands\n%P", curp);
		return;
	}
	mem(d, 1, &m);
	ldrm(7, d, &m);
	alu8(code, s);
	if(code != 7)
		ldmr(d, &m, 7);
}

/*
 * the word operations: c1 for the low byte, c2 for the high
 * byte, through A unless the z80 has them for HL
 */
static void
aluw(int c1, int c2, Adr *s, Adr *d)
{
	Mem m;
	int i, ds, ss;
	long v;

	ds = d->type;
	ss = s->type;
	if(ispair(ds) && ismem(s)) {
		memx(s, 2, &m);
		for(i = 0; i < 2; i++) {
			op(0x78 + (i? hi(ds): lo(ds)));
			op(m.pre);
			op(0x86 + 8*(i? c2: c1));
			op(m.v + i);
			op(0x47 + 8*(i? hi(ds): lo(ds)));
		}
		return;
	}
	if(!ispair(ds) || !ispair(ss) && !isimm(s)) {
		diag("bad operands\n%P", curp);
		return;
	}
	v = 0;
	if(isimm(s))
		v = vaddr(s);
	for(i = 0; i < 2; i++) {
		op(0x78 + (i? hi(ds): lo(ds)));
		if(isimm(s)) {
			op(0xc6 + 8*(i? c2: c1));
			op(i? v>>8: v);
		} else
			op(0x80 + 8*(i? c2: c1) + (i? hi(ss): lo(ss)));
		op(0x47 + 8*(i? hi(ds): lo(ds)));
	}
}

/* CB prefixed operation on a register or memory */
static void
cbop(int code, Adr *d)
{
	Mem m;

	if(isbyte(d->type)) {
		op(0xcb);
		op(code + r8(d->type));
		return;
	}
	if(!ismem(d)) {
		diag("bad operand\n%P", curp);
		return;
	}
	mem(d, 1, &m);
	switch(m.kind) {
	case Mabs:
		diag("bad operand\n%P", curp);
		return;
	case Mbc:
	case Mde:
		nota(&m, d);
	}
	if(m.kind == Mhl) {
		op(0xcb);
		op(code + 6);
		return;
	}
	op(m.pre);
	op(0xcb);
	op(m.v);
	op(code + 6);
}

static void
shiftw(int as, int d)
{
	switch(as) {
	case ASHLW:
		if(d == D_HL) {
			op(0x29);	/* ADD HL,HL */
			break;
		}
		op(0xcb); op(0x20 + lo(d));	/* SLA lo */
		op(0xcb); op(0x10 + hi(d));	/* RL hi */
		break;
	case ASHRW:
		op(0xcb); op(0x38 + hi(d));	/* SRL hi */
		op(0xcb); op(0x18 + lo(d));	/* RR lo */
		break;
	case ASARW:
		op(0xcb); op(0x28 + hi(d));	/* SRA hi */
		op(0xcb); op(0x18 + lo(d));	/* RR lo */
		break;
	}
}

static int
shcode(int as)
{
	switch(as) {
	case ASHLB:	return 0x20;
	case ASHRB:	return 0x38;
	case ASARB:	return 0x28;
	case ARLB:	return 0x10;
	case ARRB:	return 0x18;
	case ARLCB:	return 0x00;
	case ARRCB:	return 0x08;
	}
	return 0;
}

static void
shift(Prog *p)
{
	int w, d;
	long n;
	uchar *l;
	Mem m;

	w = p->as == ASHLW || p->as == ASHRW || p->as == ASARW;
	d = p->to.type;
	if(w && !ispair(d)) {
		diag("bad shift\n%P", curp);
		return;
	}
	if(p->from.type == D_NONE || isimm(&p->from)) {
		n = 1;
		if(p->from.type != D_NONE)
			n = vaddr(&p->from);
		if(w && n >= 8) {
			switch(p->as) {
			case ASHLW:
				ldrr(hi(d), lo(d));
				op(0x06 + 8*lo(d)); op(0);
				break;
			case ASHRW:
				ldrr(lo(d), hi(d));
				op(0x06 + 8*hi(d)); op(0);
				break;
			case ASARW:
				ldrr(lo(d), hi(d));
				op(0x78 + hi(d));	/* LD A,hi */
				op(0x07);		/* RLCA */
				op(0x9f);		/* SBC A,A */
				op(0x47 + 8*hi(d));
				break;
			}
			n -= 8;
		}
		for(; n > 0; n--)
			if(w)
				shiftw(p->as, d);
			else
				cbop(shcode(p->as), &p->to);
		return;
	}
	if(d == D_A) {
		diag("bad shift\n%P", curp);
		return;
	}
	if(isbyte(p->from.type))
		op(0x78 + r8(p->from.type));	/* LD A,count */
	else if(ismem(&p->from)) {
		mem(&p->from, 1, &m);
		ldrm(r8(D_A), &p->from, &m);
	} else {
		diag("bad shift\n%P", curp);
		return;
	}
	op(0xb7);			/* OR A */
	op(0x28); l = andptr; op(0);	/* JR Z,end */
	if(w)
		shiftw(p->as, d);
	else
		cbop(shcode(p->as), &p->to);
	op(0x3d);			/* DEC A */
	op(0x20); op(l+1 - (andptr+1));	/* JR NZ,loop */
	*l = andptr - (l+1);
}

static long
target(Prog *p)
{
	if(p->pcond != P)
		return p->pcond->pc;
	return vaddr(&p->to);
}

static int
near(Prog *p, long pc)
{
	long d;

	d = target(p) - (pc+2);
	return d >= -128 && d <= 127;
}

/* JR cc or JP cc; jr is -1 when the condition has no JR */
static void
jump(Prog *p, int jr, int jp)
{
	if(jr >= 0 && near(p, p->pc + (andptr-and))) {
		op(jr);
		op(target(p) - (p->pc + (andptr-and) + 1));
		return;
	}
	op(jp);
	op16(target(p));
}

/* signed jumps: JP PE,l1; JP m,target; JR end; l1: JP pl,target */
static void
jlt(Prog *p, int m, int pl)
{
	op(0xea);
	op16(p->pc + (andptr-and) + 7);
	op(m);
	op16(target(p));
	op(0x18);
	op(3);
	op(pl);
	op16(target(p));
}

/* PUSH IX; LD IX,0; ADD IX,SP; allocate the autos */
static void
frame(Prog *p)
{
	long n;

	if(!(p->mark & Frame))
		return;
	push(D_IX);
	ldpn(D_IX, 0);
	op(0xdd); op(0x39);
	n = p->to.offset;
	if(n > 8) {
		ldpn(D_HL, -n);
		op(0x39);	/* ADD HL,SP */
		op(0xf9);	/* LD SP,HL */
		return;
	}
	for(; n > 0; n--)
		op(0x3b);	/* DEC SP */
}

char*
rtname(int as)
{
	switch(as) {
	case AMULW:	return "_mulw";
	case ADIVW:	return "_divw";
	case ADIVUW:	return "_divuw";
	case AMODW:	return "_modw";
	case AMODUW:	return "_moduw";
	}
	return nil;
}

/*
 * d = d op s by a call of the runtime, which takes HL and DE
 * and returns HL; BC, DE and HL are kept but for d
 */
static void
rtcall(Prog *p)
{
	int d, s;
	Sym *f;

	d = p->to.type;
	s = p->from.type;
	if(!ispair(d) || !ispair(s) && !isimm(&p->from) && !ismem(&p->from)) {
		diag("bad operands\n%P", p);
		return;
	}
	push(D_BC);
	push(D_DE);
	push(D_HL);
	if(isimm(&p->from)) {
		push(d);
		pop(D_HL);
		ldpn(D_DE, vaddr(&p->from));
	} else if(ismem(&p->from)) {
		push(d);
		movwr(&p->from, D_DE);
		pop(D_HL);
	} else {
		push(s);
		push(d);
		pop(D_HL);
		pop(D_DE);
	}
	f = lookup(rtname(p->as), 0);
	if(f->type != STEXT)
		diag("undefined: %s", f->name);
	op(0xcd);
	op16(f->value);
	switch(d) {
	case D_HL:
		op(0x33); op(0x33);	/* INC SP; INC SP */
		pop(D_DE);
		pop(D_BC);
		break;
	case D_DE:
		op(0xeb);		/* EX DE,HL */
		pop(D_HL);
		op(0x33); op(0x33);
		pop(D_BC);
		break;
	case D_BC:
		ldrr(0, 4);		/* LD B,H */
		ldrr(1, 5);		/* LD C,L */
		pop(D_HL);
		pop(D_DE);
		op(0x33); op(0x33);
		break;
	}
}

static void
asmins1(Prog *p)
{
	Mem m;
	int c, d, s;
	long v;

	d = p->to.type;
	s = p->from.type;
	switch(p->as) {
	default:
		diag("unknown instruction %A\n%P", p->as, p);
		return;

	case ANOP:
	case ADATA:
	case AGLOBL:
	case AHISTORY:
	case ANAME:
	case ASIGNAME:
	case AEND:
		return;

	case ATEXT:
		frame(p);
		return;

	case ARET:
		if(curtext->mark & Frame) {
			op(0xdd); op(0xf9);	/* LD SP,IX */
			pop(D_IX);
		}
		op(0xc9);
		return;

	case AMOVB:
		movb(&p->from, &p->to);
		return;

	case AMOVW:
		if(isword(d))
			movwr(&p->from, d);
		else if(ismem(&p->to))
			movwm(&p->from, &p->to);
		else
			diag("bad MOVW\n%P", p);
		return;

	case AMOVBWZX:
	case AMOVBWSX:
		if(!ispair(d)) {
			diag("bad operand\n%P", p);
			return;
		}
		if(isimm(&p->from)) {
			v = vaddr(&p->from);
			ldpn(d, p->as == AMOVBWSX? (schar)v: v & 0xff);
			return;
		}
		if(isbyte(s))
			ldrr(lo(d), r8(s));
		else {
			mem(&p->from, 1, &m);
			ldrm(lo(d), &p->from, &m);
		}
		if(p->as == AMOVBWZX) {
			op(0x06 + 8*hi(d)); op(0);	/* LD hi,0 */
			return;
		}
		op(0x78 + lo(d));	/* LD A,lo */
		op(0x07);		/* RLCA */
		op(0x9f);		/* SBC A,A */
		op(0x47 + 8*hi(d));	/* LD hi,A */
		return;

	case AADDB:	alub(0, &p->from, &p->to); return;
	case AADCB:	alub(1, &p->from, &p->to); return;
	case ASUBB:	alub(2, &p->from, &p->to); return;
	case ASBCB:	alub(3, &p->from, &p->to); return;
	case AANDB:	alub(4, &p->from, &p->to); return;
	case AXORB:	alub(5, &p->from, &p->to); return;
	case AORB:	alub(6, &p->from, &p->to); return;
	case ACMPB:	alub(7, &p->from, &p->to); return;

	case AADDW:
		if(s == D_CONST && isword(d)) {
			v = vaddr(&p->from);
			if(v >= -4 && v <= 4) {
				for(; v > 0; v--) {
					c = rp(d);
					op(0x03 + 16*c);	/* INC rr */
				}
				for(; v < 0; v++) {
					c = rp(d);
					op(0x0b + 16*c);	/* DEC rr */
				}
				return;
			}
		}
		if((d == D_HL || d == D_IX || d == D_IY) && (s == D_BC || s == D_DE || s == D_SP || s == d)) {
			c = s == d? 2: rp(s);
			rp(d);
			op(0x09 + 16*c);
			return;
		}
		aluw(0, 1, &p->from, &p->to);
		return;

	case AADCW:
		if(d == D_HL && isword(s) && s != D_IX && s != D_IY) {
			op(0xed); op(0x4a + 16*rp(s));
			return;
		}
		aluw(1, 1, &p->from, &p->to);
		return;

	case ASUBW:
		if(d == D_HL && isword(s) && s != D_IX && s != D_IY) {
			op(0xb7);	/* OR A */
			op(0xed); op(0x42 + 16*rp(s));
			return;
		}
		aluw(2, 3, &p->from, &p->to);
		return;

	case ASBCW:
		if(d == D_HL && isword(s) && s != D_IX && s != D_IY) {
			op(0xed); op(0x42 + 16*rp(s));
			return;
		}
		aluw(3, 3, &p->from, &p->to);
		return;

	case AMULW:
	case ADIVW:
	case ADIVUW:
	case AMODW:
	case AMODUW:
		rtcall(p);
		return;

	case AANDW:	aluw(4, 4, &p->from, &p->to); return;
	case AXORW:	aluw(5, 5, &p->from, &p->to); return;
	case AORW:	aluw(6, 6, &p->from, &p->to); return;

	case ACMPW:
		/* the flags of d-s, d and s unchanged */
		if(d == D_HL && (s == D_BC || s == D_DE)) {
			op(0xb7);			/* OR A */
			op(0xed); op(0x42 + 16*rp(s));	/* SBC HL,s */
			op(0x09 + 16*rp(s));		/* ADD HL,s */
			return;
		}
		if(d == D_DE && s == D_HL) {
			op(0xeb);			/* EX DE,HL */
			op(0xb7);
			op(0xed); op(0x52);		/* SBC HL,DE */
			op(0x19);			/* ADD HL,DE */
			op(0xeb);
			return;
		}
		if(!ispair(d) || !ispair(s) && !isimm(&p->from)) {
			diag("bad CMPW\n%P", p);
			return;
		}
		push(D_HL);
		push(D_DE);
		if(isimm(&p->from)) {
			push(d);
			pop(D_HL);
			ldpn(D_DE, vaddr(&p->from));
		} else {
			push(s);
			push(d);
			pop(D_HL);
			pop(D_DE);
		}
		op(0xb7);
		op(0xed); op(0x52);	/* SBC HL,DE */
		pop(D_DE);
		pop(D_HL);
		return;

	case AINCB:
	case ADECB:
		c = p->as == AINCB? 0: 1;
		if(isbyte(d)) {
			op(0x04 + c + 8*r8(d));
			return;
		}
		mem(&p->to, 1, &m);
		if(m.kind == Mabs || m.kind == Mbc || m.kind == Mde) {
			ldrm(7, &p->to, &m);
			op(0x3c + c);	/* INC A */
			ldmr(&p->to, &m, 7);
			return;
		}
		memop(&m, 0x34 + c);
		return;

	case AINCW:
	case ADECW:
		if(!isword(d)) {
			diag("bad operand\n%P", p);
			return;
		}
		c = rp(d);
		op((p->as == AINCW? 0x03: 0x0b) + 16*c);
		return;

	case ANEGB:
	case ACOMB:
		c = p->as == ANEGB;
		if(d == D_A) {
			if(c) {
				op(0xed); op(0x44);	/* NEG */
			} else
				op(0x2f);		/* CPL */
			return;
		}
		if(!isbyte(d)) {
			diag("bad operand\n%P", p);
			return;
		}
		op(0x78 + r8(d));
		if(c) {
			op(0xed); op(0x44);
		} else
			op(0x2f);
		op(0x47 + 8*r8(d));
		return;

	case ANEGW:
		if(!ispair(d)) {
			diag("bad operand\n%P", p);
			return;
		}
		op(0xaf);		/* XOR A */
		op(0x90 + lo(d));	/* SUB lo */
		op(0x47 + 8*lo(d));	/* LD lo,A */
		op(0x9f);		/* SBC A,A */
		op(0x90 + hi(d));	/* SUB hi */
		op(0x47 + 8*hi(d));	/* LD hi,A */
		return;

	case ACOMW:
		if(!ispair(d)) {
			diag("bad operand\n%P", p);
			return;
		}
		op(0x78 + lo(d)); op(0x2f); op(0x47 + 8*lo(d));
		op(0x78 + hi(d)); op(0x2f); op(0x47 + 8*hi(d));
		return;

	case ASHLB:
	case ASHRB:
	case ASARB:
	case ARLB:
	case ARRB:
	case ARLCB:
	case ARRCB:
	case ASHLW:
	case ASHRW:
	case ASARW:
		shift(p);
		return;

	case ABIT:
	case ASET:
	case ARES:
		v = vaddr(&p->from);
		if(!isimm(&p->from) || v < 0 || v > 7) {
			diag("bad bit\n%P", p);
			return;
		}
		c = p->as == ABIT? 0x40: p->as == ASET? 0xc0: 0x80;
		cbop(c + 8*v, &p->to);
		return;

	case APUSHW:
		push(d);
		return;

	case APOPW:
		pop(d);
		return;

	case AXCHGW:
		if(s == D_DE && d == D_HL) {
			op(0xeb);
			return;
		}
		if(s == D_INDIR+D_SP && (d == D_HL || d == D_IX || d == D_IY)) {
			rp(d);
			op(0xe3);
			return;
		}
		diag("bad XCHGW\n%P", p);
		return;

	case AINB:
		if(isimm(&p->from) && d == D_A) {
			op(0xdb); op(vaddr(&p->from));
			return;
		}
		if(s == D_INDIR+D_C && isr8(d)) {
			op(0xed); op(0x40 + 8*r8(d));
			return;
		}
		diag("bad INB\n%P", p);
		return;

	case AOUTB:
		if(isimm(&p->to) && s == D_A) {
			op(0xd3); op(vaddr(&p->to));
			return;
		}
		if(d == D_INDIR+D_C && isr8(s)) {
			op(0xed); op(0x41 + 8*r8(s));
			return;
		}
		diag("bad OUTB\n%P", p);
		return;

	case ACALL:
		if(d == D_INDIR+D_HL || d == D_HL || d == D_INDIR+D_IX || d == D_IX) {
			c = d == D_IX || d == D_INDIR+D_IX;
			op(0xcd);
			op16(p->pc + 5);	/* CALL l1 */
			op(0x18);
			op(1+c);		/* JR l2 */
			if(c)
				op(0xdd);
			op(0xe9);		/* l1: JP (HL); l2: */
			return;
		}
		op(0xcd);
		op16(target(p));
		return;

	case AJMP:
		if(d == D_INDIR+D_HL || d == D_HL) {
			op(0xe9);
			return;
		}
		if(d == D_INDIR+D_IX || d == D_IX || d == D_INDIR+D_IY || d == D_IY) {
			rp(d == D_IX || d == D_INDIR+D_IX? D_IX: D_IY);
			op(0xe9);
			return;
		}
		jump(p, 0x18, 0xc3);
		return;

	case AJEQ:	jump(p, 0x28, 0xca); return;
	case AJNE:	jump(p, 0x20, 0xc2); return;
	case AJCS:	jump(p, 0x38, 0xda); return;
	case AJCC:	jump(p, 0x30, 0xd2); return;
	case AJMI:	jump(p, -1, 0xfa); return;
	case AJPL:	jump(p, -1, 0xf2); return;
	case AJPE:	jump(p, -1, 0xea); return;
	case AJPO:	jump(p, -1, 0xe2); return;
	case AJLT:	jlt(p, 0xfa, 0xf2); return;
	case AJGE:	jlt(p, 0xf2, 0xfa); return;
	case AJGT:
		op(0x28); op(11);	/* JR Z,end */
		jlt(p, 0xf2, 0xfa);
		return;
	case AJLE:
		jump(p, -1, 0xca);	/* JP Z,target */
		jlt(p, 0xfa, 0xf2);
		return;
	case AJHI:
		op(0x28); op(3);	/* JR Z,end */
		jump(p, -1, 0xd2);	/* JP NC,target */
		return;
	case AJLS:
		jump(p, -1, 0xda);	/* JP C,target */
		jump(p, -1, 0xca);	/* JP Z,target */
		return;
	case ADJNZ:
		if(near(p, p->pc)) {
			jump(p, 0x10, 0);
			return;
		}
		op(0x05);		/* DEC B */
		jump(p, -1, 0xc2);	/* JP NZ,target */
		return;

	case AIM:
		v = vaddr(&p->from);
		if(v < 0 || v > 2) {
			diag("bad IM\n%P", p);
			return;
		}
		op(0xed); op(v == 0? 0x46: v == 1? 0x56: 0x5e);
		return;

	case ARST:
		v = vaddr(&p->from);
		if(v & ~0x38) {
			diag("bad RST\n%P", p);
			return;
		}
		op(0xc7 + v);
		return;

	case ABYTE:
		op(vaddr(&p->from));
		return;

	case AWORD:
		op16(vaddr(&p->from));
		return;

	case ACCF:	op(0x3f); return;
	case ADAA:	op(0x27); return;
	case ADI:	op(0xf3); return;
	case AEI:	op(0xfb); return;
	case AEXAF:	op(0x08); return;
	case AEXX:	op(0xd9); return;
	case AHALT:	op(0x76); return;
	case ASCF:	op(0x37); return;
	case ARLA:	op(0x17); return;
	case ARLCA:	op(0x07); return;
	case ARRA:	op(0x1f); return;
	case ARRCA:	op(0x0f); return;
	case ACPD:	op(0xed); op(0xa9); return;
	case ACPDR:	op(0xed); op(0xb9); return;
	case ACPI:	op(0xed); op(0xa1); return;
	case ACPIR:	op(0xed); op(0xb1); return;
	case AIND:	op(0xed); op(0xaa); return;
	case AINDR:	op(0xed); op(0xba); return;
	case AINI:	op(0xed); op(0xa2); return;
	case AINIR:	op(0xed); op(0xb2); return;
	case ALDD:	op(0xed); op(0xa8); return;
	case ALDDR:	op(0xed); op(0xb8); return;
	case ALDI:	op(0xed); op(0xa0); return;
	case ALDIR:	op(0xed); op(0xb0); return;
	case AOTDR:	op(0xed); op(0xbb); return;
	case AOTIR:	op(0xed); op(0xb3); return;
	case AOUTD:	op(0xed); op(0xab); return;
	case AOUTI:	op(0xed); op(0xa3); return;
	case ARETI:	op(0xed); op(0x4d); return;
	case ARETN:	op(0xed); op(0x45); return;
	case ARLD:	op(0xed); op(0x6f); return;
	case ARRD:	op(0xed); op(0x67); return;
	}
}

void
asmins(Prog *p)
{
	curp = p;
	andptr = and;
	asmins1(p);
}
