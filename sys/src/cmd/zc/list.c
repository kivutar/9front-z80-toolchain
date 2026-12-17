#define EXTERN
#include "gc.h"

void
listinit(void)
{

	fmtinstall('A', Aconv);
	fmtinstall('P', Pconv);
	fmtinstall('S', Sconv);
	fmtinstall('D', Dconv);
	fmtinstall('R', Rconv);
}

int
Pconv(Fmt *fp)
{
	Prog *p;

	p = va_arg(fp->args, Prog*);
	if(p->as == ADATA)
		return fmtprint(fp, "	%A	%D/%d,%D",
			p->as, &p->from, p->from.scale, &p->to);
	else if(p->as == ATEXT)
		return fmtprint(fp, "	%A	%D,%d,%D",
			p->as, &p->from, p->from.scale, &p->to);
	else
		return fmtprint(fp, "	%A	%D,%D",
			p->as, &p->from, &p->to);
}

int
Aconv(Fmt *fp)
{
	int i;

	i = va_arg(fp->args, int);
	return fmtstrcpy(fp, anames[i]);
}

int
Dconv(Fmt *fp)
{
	char str[40];
	Adr *a;
	int i;

	a = va_arg(fp->args, Adr*);
	i = a->type;
	if(i >= D_INDIR) {
		if(a->offset)
			snprint(str, sizeof(str), "%ld(%R)", a->offset, i-D_INDIR);
		else
			snprint(str, sizeof(str), "(%R)", i-D_INDIR);
		goto brk;
	}
	switch(i) {

	default:
		if(a->offset)
			snprint(str, sizeof(str), "$%ld,%R", a->offset, i);
		else
			snprint(str, sizeof(str), "%R", i);
		break;

	case D_NONE:
		str[0] = 0;
		break;

	case D_BRANCH:
		snprint(str, sizeof(str), "%ld(PC)", a->offset-pc);
		break;

	case D_EXTERN:
		snprint(str, sizeof(str), "%s+%ld(SB)", a->sym->name, a->offset);
		break;

	case D_STATIC:
		snprint(str, sizeof(str), "%s<>+%ld(SB)", a->sym->name, a->offset);
		break;

	case D_AUTO:
		snprint(str, sizeof(str), "%s+%ld(SP)", a->sym->name, a->offset);
		break;

	case D_PARAM:
		if(a->sym)
			snprint(str, sizeof(str), "%s+%ld(FP)", a->sym->name, a->offset);
		else
			snprint(str, sizeof(str), "%ld(FP)", a->offset);
		break;

	case D_CONST:
		snprint(str, sizeof(str), "$%ld", a->offset);
		break;

	case D_FCONST:
		snprint(str, sizeof(str), "$(%.17e)", a->dval);
		break;

	case D_SCONST:
		snprint(str, sizeof(str), "$\"%S\"", a->sval);
		break;

	case D_ADDR:
		a->type = a->index;
		a->index = D_NONE;
		snprint(str, sizeof(str), "$%D", a);
		a->index = a->type;
		a->type = D_ADDR;
		break;
	}
brk:
	return fmtstrcpy(fp, str);
}

char*	regstr[] =
{
	"A",		/* [D_A] */
	"B",
	"C",
	"D",
	"E",
	"H",
	"L",
	"I",
	"R",

	"AF",		/* [D_AF] */
	"BC",
	"DE",
	"HL",
	"SP",
	"IX",
	"IY",

[D_NONE]	"NONE",
};

int
Rconv(Fmt *fp)
{
	int r;

	r = va_arg(fp->args, int);
	if(r >= D_A && r <= D_NONE && regstr[r] != nil)
		return fmtprint(fp, "%s", regstr[r]);
	else
		return fmtprint(fp, "gok(%d)", r);
}

int
Sconv(Fmt *fp)
{
	int i, c;
	char str[30], *p, *a;

	a = va_arg(fp->args, char*);
	p = str;
	for(i=0; i<sizeof(double); i++) {
		c = a[i] & 0xff;
		if(c >= 'a' && c <= 'z' ||
		   c >= 'A' && c <= 'Z' ||
		   c >= '0' && c <= '9') {
			*p++ = c;
			continue;
		}
		*p++ = '\\';
		switch(c) {
		default:
			if(c < 040 || c >= 0177)
				break;	/* not portable */
			p[-1] = c;
			continue;
		case 0:
			*p++ = 'z';
			continue;
		case '\\':
		case '"':
			*p++ = c;
			continue;
		case '\n':
			*p++ = 'n';
			continue;
		case '\t':
			*p++ = 't';
			continue;
		}
		*p++ = (c>>6) + '0';
		*p++ = ((c>>3) & 7) + '0';
		*p++ = (c & 7) + '0';
	}
	*p = 0;
	return fmtstrcpy(fp, str);
}
