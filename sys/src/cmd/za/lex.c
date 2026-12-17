#include <ctype.h>
#define	EXTERN
#include "a.h"
#include "y.tab.h"

void
main(int argc, char *argv[])
{
	char *p;
	int nout, nproc, status, i, c;

	thechar = 'z';
	thestring = "z80";
	memset(debug, 0, sizeof(debug));
	cinit();
	outfile = 0;
	include[ninclude++] = ".";
	ARGBEGIN {
	default:
		c = ARGC();
		if(c >= 0 || c < sizeof(debug))
			debug[c] = 1;
		break;

	case 'o':
		outfile = ARGF();
		break;

	case 'D':
		p = ARGF();
		if(p)
			Dlist[nDlist++] = p;
		break;

	case 'I':
		p = ARGF();
		setinclude(p);
		break;
	} ARGEND
	if(*argv == 0) {
		print("usage: %Ca [-options] file.s\n", thechar);
		errorexit();
	}
	if(argc > 1 && systemtype(Windows)){
		print("can't assemble multiple files on windows\n");
		errorexit();
	}
	if(argc > 1 && !systemtype(Windows)) {
		nproc = 1;
		if(p = getenv("NPROC"))
			nproc = atol(p);	/* */
		c = 0;
		nout = 0;
		for(;;) {
			while(nout < nproc && argc > 0) {
				i = myfork();
				if(i < 0) {
					i = mywait(&status);
					if(i < 0)
						errorexit();
					if(status)
						c++;
					nout--;
					continue;
				}
				if(i == 0) {
					print("%s:\n", *argv);
					if(assemble(*argv))
						errorexit();
					exits(0);
				}
				nout++;
				argc--;
				argv++;
			}
			i = mywait(&status);
			if(i < 0) {
				if(c)
					errorexit();
				exits(0);
			}
			if(status)
				c++;
			nout--;
		}
	}
	if(assemble(argv[0]))
		errorexit();
	exits(0);
}

int
assemble(char *file)
{
	char *ofile, *p;
	int i, of;

	ofile = strdup(file);
	p = utfrrune(ofile, pathchar());
	if(p) {
		include[0] = ofile;
		*p++ = 0;
	} else
		p = ofile;
	if(outfile == 0) {
		if(p){
			outfile = p;
			p = utfrrune(outfile, '.');
			if(p)
				if(p[1] == 's' && p[2] == 0)
					p[0] = 0;
			outfile = smprint("%s.%C", outfile, thechar);
		} else
			outfile = "/dev/null";
	}
	p = getenv("INCLUDE");
	if(p) {
		setinclude(p);
	} else {
		if(systemtype(Plan9))
			setinclude(smprint("/%s/include", thestring));
	}

	of = mycreat(outfile, 0664);
	if(of < 0) {
		yyerror("%Ca: cannot create %s", thechar, outfile);
		errorexit();
	}
	Binit(&obuf, of, OWRITE);

	pass = 1;
	pinit(file);
	for(i=0; i<nDlist; i++)
		dodefine(Dlist[i]);
	yyparse();
	if(nerrors) {
		cclean();
		return nerrors;
	}

	pass = 2;
	outhist();
	pinit(file);
	for(i=0; i<nDlist; i++)
		dodefine(Dlist[i]);
	yyparse();
	cclean();
	return nerrors;
}

struct
{
	char	*name;
	ushort	type;
	ushort	value;
} itab[] =
{
	"SP",		LSP,	D_AUTO,
	"SB",		LSB,	D_EXTERN,
	"FP",		LFP,	D_PARAM,
	"PC",		LPC,	D_BRANCH,

	"A",		LBREG,	D_A,
	"B",		LBREG,	D_B,
	"C",		LBREG,	D_C,
	"D",		LBREG,	D_D,
	"E",		LBREG,	D_E,
	"H",		LBREG,	D_H,
	"L",		LBREG,	D_L,
	"I",		LBREG,	D_I,
	"R",		LBREG,	D_R,

	"AF",		LWREG,	D_AF,
	"BC",		LWREG,	D_BC,
	"DE",		LWREG,	D_DE,
	"HL",		LWREG,	D_HL,
	"IX",		LWREG,	D_IX,
	"IY",		LWREG,	D_IY,

	"ADCB",		LTYPE3,	AADCB,
	"ADCW",		LTYPE3,	AADCW,
	"ADDB",		LTYPE3,	AADDB,
	"ADDW",		LTYPE3,	AADDW,
	"ANDB",		LTYPE3,	AANDB,
	"ANDW",		LTYPE3,	AANDW,
	"BIT",		LTYPE3,	ABIT,
	"BYTE",		LTYPE2,	ABYTE,
	"CALL",		LTYPEC,	ACALL,
	"CCF",		LTYPE0,	ACCF,
	"CMPB",		LTYPE3,	ACMPB,
	"CMPW",		LTYPE3,	ACMPW,
	"COMB",		LTYPE1,	ACOMB,
	"COMW",		LTYPE1,	ACOMW,
	"CPD",		LTYPE0,	ACPD,
	"CPDR",		LTYPE0,	ACPDR,
	"CPI",		LTYPE0,	ACPI,
	"CPIR",		LTYPE0,	ACPIR,
	"DAA",		LTYPE0,	ADAA,
	"DATA",		LTYPED,	ADATA,
	"DECB",		LTYPE1,	ADECB,
	"DECW",		LTYPE1,	ADECW,
	"DI",		LTYPE0,	ADI,
	"DIVUW",		LTYPE3,	ADIVUW,
	"DIVW",		LTYPE3,	ADIVW,
	"DJNZ",		LTYPEC,	ADJNZ,
	"EI",		LTYPE0,	AEI,
	"EXAF",		LTYPE0,	AEXAF,
	"EXX",		LTYPE0,	AEXX,
	"GLOBL",		LTYPEG,	AGLOBL,
	"HALT",		LTYPE0,	AHALT,
	"IM",		LTYPE2,	AIM,
	"INB",		LTYPE3,	AINB,
	"INCB",		LTYPE1,	AINCB,
	"INCW",		LTYPE1,	AINCW,
	"IND",		LTYPE0,	AIND,
	"INDR",		LTYPE0,	AINDR,
	"INI",		LTYPE0,	AINI,
	"INIR",		LTYPE0,	AINIR,
	"JCC",		LTYPEC,	AJCC,
	"JCS",		LTYPEC,	AJCS,
	"JEQ",		LTYPEC,	AJEQ,
	"JGE",		LTYPEC,	AJGE,
	"JGT",		LTYPEC,	AJGT,
	"JHI",		LTYPEC,	AJHI,
	"JLE",		LTYPEC,	AJLE,
	"JLS",		LTYPEC,	AJLS,
	"JLT",		LTYPEC,	AJLT,
	"JMI",		LTYPEC,	AJMI,
	"JMP",		LTYPEC,	AJMP,
	"JNE",		LTYPEC,	AJNE,
	"JPE",		LTYPEC,	AJPE,
	"JPL",		LTYPEC,	AJPL,
	"JPO",		LTYPEC,	AJPO,
	"LDD",		LTYPE0,	ALDD,
	"LDDR",		LTYPE0,	ALDDR,
	"LDI",		LTYPE0,	ALDI,
	"LDIR",		LTYPE0,	ALDIR,
	"MODUW",		LTYPE3,	AMODUW,
	"MODW",		LTYPE3,	AMODW,
	"MOVB",		LTYPE3,	AMOVB,
	"MOVBWSX",	LTYPE3,	AMOVBWSX,
	"MOVBWZX",	LTYPE3,	AMOVBWZX,
	"MOVW",		LTYPE3,	AMOVW,
	"MULW",		LTYPE3,	AMULW,
	"NEGB",		LTYPE1,	ANEGB,
	"NEGW",		LTYPE1,	ANEGW,
	"NOP",		LTYPEN,	ANOP,
	"ORB",		LTYPE3,	AORB,
	"ORW",		LTYPE3,	AORW,
	"OTDR",		LTYPE0,	AOTDR,
	"OTIR",		LTYPE0,	AOTIR,
	"OUTB",		LTYPE4,	AOUTB,
	"OUTD",		LTYPE0,	AOUTD,
	"OUTI",		LTYPE0,	AOUTI,
	"POPW",		LTYPE1,	APOPW,
	"PUSHW",		LTYPE1,	APUSHW,
	"RES",		LTYPE3,	ARES,
	"RET",		LTYPE0,	ARET,
	"RETI",		LTYPE0,	ARETI,
	"RETN",		LTYPE0,	ARETN,
	"RLA",		LTYPE0,	ARLA,
	"RLB",		LTYPE3,	ARLB,
	"RLCA",		LTYPE0,	ARLCA,
	"RLCB",		LTYPE3,	ARLCB,
	"RLD",		LTYPE0,	ARLD,
	"RRA",		LTYPE0,	ARRA,
	"RRB",		LTYPE3,	ARRB,
	"RRCA",		LTYPE0,	ARRCA,
	"RRCB",		LTYPE3,	ARRCB,
	"RRD",		LTYPE0,	ARRD,
	"RST",		LTYPE2,	ARST,
	"SARB",		LTYPE3,	ASARB,
	"SARW",		LTYPE3,	ASARW,
	"SBCB",		LTYPE3,	ASBCB,
	"SBCW",		LTYPE3,	ASBCW,
	"SCF",		LTYPE0,	ASCF,
	"SET",		LTYPE3,	ASET,
	"SHLB",		LTYPE3,	ASHLB,
	"SHLW",		LTYPE3,	ASHLW,
	"SHRB",		LTYPE3,	ASHRB,
	"SHRW",		LTYPE3,	ASHRW,
	"SUBB",		LTYPE3,	ASUBB,
	"SUBW",		LTYPE3,	ASUBW,
	"TEXT",		LTYPET,	ATEXT,
	"WORD",		LTYPE2,	AWORD,
	"XCHGW",		LTYPE3,	AXCHGW,
	"XORB",		LTYPE3,	AXORB,
	"XORW",		LTYPE3,	AXORW,

	0
};

void
cinit(void)
{
	Sym *s;
	int i;

	nullgen.sym = S;
	nullgen.offset = 0;
	if(FPCHIP)
		nullgen.dval = 0;
	for(i=0; i<sizeof(nullgen.sval); i++)
		nullgen.sval[i] = 0;
	nullgen.type = D_NONE;
	nullgen.index = D_NONE;
	nullgen.scale = 0;

	nerrors = 0;
	iostack = I;
	iofree = I;
	peekc = IGN;
	for(i=0; i<NHASH; i++)
		hash[i] = S;
	for(i=0; itab[i].name; i++) {
		s = slookup(itab[i].name);
		if(s->type != LNAME)
			yyerror("double initialization %s", itab[i].name);
		s->type = itab[i].type;
		s->value = itab[i].value;
	}

	pathname = allocn(pathname, 0, 100);
	if(mygetwd(pathname, 99) == 0) {
		pathname = allocn(pathname, 100, 900);
		if(mygetwd(pathname, 999) == 0)
			strcpy(pathname, "/???");
	}
}

void
syminit(Sym *s)
{

	s->type = LNAME;
	s->value = 0;
}

void
cclean(void)
{
	Gen2 g2;

	g2.from = nullgen;
	g2.to = nullgen;
	outcode(AEND, &g2);
	Bflush(&obuf);
}

void
zname(char *n, int t, int s)
{

	Bputc(&obuf, ANAME);		/* as(2) */
	Bputc(&obuf, ANAME>>8);
	Bputc(&obuf, t);		/* type */
	Bputc(&obuf, s);		/* sym */
	while(*n) {
		Bputc(&obuf, *n);
		n++;
	}
	Bputc(&obuf, 0);
}

void
zaddr(Gen *a, int s)
{
	long l;
	int i, t;
	char *n;
	Ieee e;

	t = 0;
	if(a->index != D_NONE || a->scale != 0)
		t |= T_INDEX;
	if(a->offset != 0)
		t |= T_OFFSET;
	if(s != 0)
		t |= T_SYM;

	switch(a->type) {
	default:
		t |= T_TYPE;
		break;
	case D_FCONST:
		t |= T_FCONST;
		break;
	case D_SCONST:
		t |= T_SCONST;
		break;
	case D_NONE:
		break;
	}
	Bputc(&obuf, t);

	if(t & T_INDEX) {	/* implies index, scale */
		Bputc(&obuf, a->index);
		Bputc(&obuf, a->scale);
	}
	if(t & T_OFFSET) {	/* implies offset */
		l = a->offset;
		Bputc(&obuf, l);
		Bputc(&obuf, l>>8);
		Bputc(&obuf, l>>16);
		Bputc(&obuf, l>>24);
	}
	if(t & T_SYM)		/* implies sym */
		Bputc(&obuf, s);
	if(t & T_FCONST) {
		ieeedtod(&e, a->dval);
		l = e.l;
		Bputc(&obuf, l);
		Bputc(&obuf, l>>8);
		Bputc(&obuf, l>>16);
		Bputc(&obuf, l>>24);
		l = e.h;
		Bputc(&obuf, l);
		Bputc(&obuf, l>>8);
		Bputc(&obuf, l>>16);
		Bputc(&obuf, l>>24);
		return;
	}
	if(t & T_SCONST) {
		n = a->sval;
		for(i=0; i<NSNAME; i++) {
			Bputc(&obuf, *n);
			n++;
		}
		return;
	}
	if(t & T_TYPE)
		Bputc(&obuf, a->type);
}

void
outcode(int a, Gen2 *g2)
{
	int sf, st, t;
	Sym *s;

	if(pass == 1)
		goto out;

jackpot:
	sf = 0;
	s = g2->from.sym;
	while(s != S) {
		sf = s->sym;
		if(sf < 0 || sf >= NSYM)
			sf = 0;
		t = g2->from.type;
		if(t == D_ADDR)
			t = g2->from.index;
		if(h[sf].type == t)
		if(h[sf].sym == s)
			break;
		zname(s->name, t, sym);
		s->sym = sym;
		h[sym].sym = s;
		h[sym].type = t;
		sf = sym;
		sym++;
		if(sym >= NSYM)
			sym = 1;
		break;
	}
	st = 0;
	s = g2->to.sym;
	while(s != S) {
		st = s->sym;
		if(st < 0 || st >= NSYM)
			st = 0;
		t = g2->to.type;
		if(t == D_ADDR)
			t = g2->to.index;
		if(h[st].type == t)
		if(h[st].sym == s)
			break;
		zname(s->name, t, sym);
		s->sym = sym;
		h[sym].sym = s;
		h[sym].type = t;
		st = sym;
		sym++;
		if(sym >= NSYM)
			sym = 1;
		if(st == sf)
			goto jackpot;
		break;
	}
	Bputc(&obuf, a);
	Bputc(&obuf, a>>8);
	Bputc(&obuf, lineno);
	Bputc(&obuf, lineno>>8);
	Bputc(&obuf, lineno>>16);
	Bputc(&obuf, lineno>>24);
	zaddr(&g2->from, sf);
	zaddr(&g2->to, st);

out:
	if(a != AGLOBL && a != ADATA)
		pc++;
}

void
outhist(void)
{
	Gen g;
	Hist *h;
	char *p, *q, *op, c;
	int n;

	g = nullgen;
	c = pathchar();
	for(h = hist; h != H; h = h->link) {
		p = h->name;
		op = 0;
		/* on windows skip drive specifier in pathname */
		if(systemtype(Windows) && p && p[1] == ':'){
			p += 2;
			c = *p;
		}
		if(p && p[0] != c && h->offset == 0 && pathname){
			/* on windows skip drive specifier in pathname */
			if(systemtype(Windows) && pathname[1] == ':') {
				op = p;
				p = pathname+2;
				c = *p;
			} else if(pathname[0] == c){
				op = p;
				p = pathname;
			}
		}
		while(p) {
			q = strchr(p, c);
			if(q) {
				n = q-p;
				if(n == 0){
					n = 1;	/* leading "/" */
					*p = '/';	/* don't emit "\" on windows */
				}
				q++;
			} else {
				n = strlen(p);
				q = 0;
			}
			if(n) {
				Bputc(&obuf, ANAME);
				Bputc(&obuf, ANAME>>8);
				Bputc(&obuf, D_FILE);	/* type */
				Bputc(&obuf, 1);	/* sym */
				Bputc(&obuf, '<');
				Bwrite(&obuf, p, n);
				Bputc(&obuf, 0);
			}
			p = q;
			if(p == 0 && op) {
				p = op;
				op = 0;
			}
		}
		g.offset = h->offset;

		Bputc(&obuf, AHISTORY);
		Bputc(&obuf, AHISTORY>>8);
		Bputc(&obuf, h->line);
		Bputc(&obuf, h->line>>8);
		Bputc(&obuf, h->line>>16);
		Bputc(&obuf, h->line>>24);
		zaddr(&nullgen, 0);
		zaddr(&g, 0);
	}
}

#include "../cc/lexbody"
#include "../cc/macbody"
#include "../cc/compat"
