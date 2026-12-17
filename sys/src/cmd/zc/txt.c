#include "gc.h"

void
ginit(void)
{
	int i;

	thechar = 'z';
	thestring = "z80";
	listinit();
	nstring = 0;
	mnstring = 0;
	pc = 0;
	breakpc = -1;
	continpc = -1;
	cases = C;
	firstp = P;
	lastp = P;
	tfield = types[TINT];

	typeswitch = typechl;

	zprog.link = P;
	zprog.as = AXXX;
	zprog.from.type = D_NONE;
	zprog.from.index = D_NONE;
	zprog.from.scale = 0;
	zprog.to = zprog.from;

	regnode.op = OREGISTER;
	regnode.class = CEXREG;
	regnode.reg = D_HL;
	regnode.complex = 0;
	regnode.addable = 11;
	regnode.type = types[TINT];

	constnode.op = OCONST;
	constnode.class = CXXX;
	constnode.complex = 0;
	constnode.addable = 20;
	constnode.type = types[TINT];

	nodsafe = new(ONAME, Z, Z);
	nodsafe->sym = slookup(".safe");
	nodsafe->type = types[TINT];
	nodsafe->etype = types[TINT]->etype;
	nodsafe->class = CAUTO;
	complex(nodsafe);

	nodret = new(ONAME, Z, Z);
	nodret->sym = slookup(".ret");
	nodret->type = types[TIND];
	nodret->etype = TIND;
	nodret->class = CPARAM;
	nodret = new(OIND, nodret, Z);
	complex(nodret);

	for(i=0; i<nelem(reg); i++)
		reg[i] = 1;
	reg[D_BC] = 0;
	reg[D_DE] = 0;
	reg[D_HL] = 0;
}

/* const data and string literals stay in rom */
static int
isrodata(Type *t)
{
	while(t->etype == TARRAY)
		t = t->link;
	return (t->garb & GCONSTNT) != 0;
}

void
gclean(void)
{
	int i;
	Sym *s;

	for(i=D_BC; i<=D_HL; i++)
		if(reg[i])
			diag(Z, "reg %R left allocated", i);
	while(mnstring)
		outstring("", 1L);
	symstring->type->width = nstring;
	for(i=0; i<NHASH; i++)
	for(s = hash[i]; s != S; s = s->link) {
		if(s->type == T)
			continue;
		if(s->type->width == 0)
			continue;
		if(s->class != CGLOBL && s->class != CSTATIC)
			continue;
		if(s->type == types[TENUM])
			continue;
		gpseudo(AGLOBL, s, nodconst(s->type->width));
		if(s == symstring || isrodata(s->type))
			p->from.scale |= RODATA;
	}
	nextpc();
	p->as = AEND;
	outcode();
}

void
nextpc(void)
{

	p = alloc(sizeof(*p));
	*p = zprog;
	p->lineno = nearln;
	pc++;
	if(firstp == P) {
		firstp = p;
		lastp = p;
		return;
	}
	lastp->link = p;
	lastp = p;
}

void
gargs(Node *n, Node *tn1, Node *tn2)
{
	long regs;
	Node fnxargs[20], *fnxp;

	regs = cursafe;

	fnxp = fnxargs;
	garg1(n, tn1, tn2, 0, &fnxp);	/* compile fns to temps */

	curarg = 0;
	fnxp = fnxargs;
	garg1(n, tn1, tn2, 1, &fnxp);	/* compile normal args and temps */

	cursafe = regs;
}

int
nareg(void)
{
	int i, n;

	n = 0;
	for(i=D_BC; i<=D_HL; i++)
		if(reg[i] == 0)
			n++;
	return n;
}

void
garg1(Node *n, Node *tn1, Node *tn2, int f, Node **fnxp)
{
	Node nod;

	if(n == Z)
		return;
	if(n->op == OLIST) {
		garg1(n->left, tn1, tn2, f, fnxp);
		garg1(n->right, tn1, tn2, f, fnxp);
		return;
	}
	if(f == 0) {
		if(n->complex >= FNX) {
			regsalloc(*fnxp, n);
			nod = znode;
			nod.op = OAS;
			nod.left = *fnxp;
			nod.right = n;
			nod.type = n->type;
			cgen(&nod, Z);
			(*fnxp)++;
		}
		return;
	}
	if(typesuv[n->type->etype]) {
		regaalloc(tn2, n);
		if(n->complex >= FNX) {
			sugen(*fnxp, tn2, n->type->width);
			(*fnxp)++;
		} else
			sugen(n, tn2, n->type->width);
		return;
	}
	if(vconst(n) == 0) {
		regaalloc(tn2, n);
		gmove(n, tn2);
		return;
	}
	regalloc(tn1, n, Z);
	if(n->complex >= FNX) {
		cgen(*fnxp, tn1);
		(*fnxp)++;
	} else
		cgen(n, tn1);
	regaalloc(tn2, n);
	gmove(tn1, tn2);
	regfree(tn1);
}

Node*
nodconst(long v)
{
	constnode.vconst = v;
	return &constnode;
}

int
isreg(Node *n, int r)
{

	if(n->op == OREGISTER)
		if(n->reg == r)
			return 1;
	return 0;
}

int
nodreg(Node *n, Node *nn, int r)
{

	*n = regnode;
	n->reg = r;
	if(reg[r] == 0)
		return 0;
	if(nn != Z) {
		n->type = nn->type;
		n->lineno = nn->lineno;
		if(nn->op == OREGISTER)
		if(nn->reg == r)
			return 0;
	}
	return 1;
}

void
regret(Node *n, Node *nn)
{
	nodreg(n, nn, REGRET);
	reg[REGRET]++;
}

void
regalloc(Node *n, Node *tn, Node *o)
{
	int i;

	switch(tn->type->etype) {
	case TCHAR:
	case TUCHAR:
	case TSHORT:
	case TUSHORT:
	case TINT:
	case TUINT:
	case TIND:
		if(o != Z && o->op == OREGISTER) {
			i = o->reg;
			if(i >= D_BC && i <= D_HL)
				goto out;
		}
		for(i=D_HL; i>=D_BC; i--)
			if(reg[i] == 0)
				goto out;
		diag(tn, "out of fixed registers");
		goto err;
	}
	diag(tn, "unknown type in regalloc: %T", tn->type);
err:
	i = 0;
out:
	if(i)
		reg[i]++;
	nodreg(n, tn, i);
}

void
regialloc(Node *n, Node *tn, Node *o)
{
	Node nod;

	nod = *tn;
	nod.type = types[TIND];
	regalloc(n, &nod, o);
}

void
regfree(Node *n)
{
	int i;

	i = 0;
	if(n->op != OREGISTER && n->op != OINDREG)
		goto err;
	i = n->reg;
	if(i < 0 || i >= nelem(reg))
		goto err;
	if(reg[i] <= 0)
		goto err;
	reg[i]--;
	return;
err:
	diag(n, "error in regfree: %R", i);
}

void
regsalloc(Node *n, Node *nn)
{
	cursafe = align(cursafe, nn->type, Aaut3);
	maxargsafe = maxround(maxargsafe, cursafe+curarg);
	*n = *nodsafe;
	n->xoffset = -(stkoff + cursafe);
	n->type = nn->type;
	n->etype = nn->type->etype;
	n->lineno = nn->lineno;
}

void
regaalloc(Node *n, Node *nn)
{
	curarg = align(curarg, nn->type, Aarg1);
	*n = *nn;
	n->op = OINDREG;
	n->reg = REGSP;
	n->xoffset = curarg;
	n->complex = 0;
	n->addable = 20;
	curarg = align(curarg, nn->type, Aarg2);
	maxargsafe = maxround(maxargsafe, cursafe+curarg);
}

void
regind(Node *n, Node *nn)
{

	if(n->op != OREGISTER) {
		diag(n, "regind not OREGISTER");
		return;
	}
	n->op = OINDREG;
	n->type = nn->type;
}

void
naddr(Node *n, Adr *a)
{
	long v;

	a->type = D_NONE;
	if(n == Z)
		return;
	switch(n->op) {
	default:
	bad:
		diag(n, "bad in naddr: %O %D", n->op, a);
		break;

	case OREGISTER:
		a->type = n->reg;
		a->sym = S;
		break;

	case OIND:
		naddr(n->left, a);
		if(a->type >= D_BC && a->type <= D_HL)
			a->type += D_INDIR;
		else
		if(a->type == D_CONST)
			a->type = D_NONE+D_INDIR;
		else
		if(a->type == D_ADDR) {
			a->type = a->index;
			a->index = D_NONE;
		} else
			goto bad;
		break;

	case OINDREG:
		a->type = n->reg+D_INDIR;
		a->sym = S;
		a->offset = n->xoffset;
		break;

	case ONAME:
		a->etype = n->etype;
		a->type = D_STATIC;
		a->sym = n->sym;
		a->offset = n->xoffset;
		if(n->class == CSTATIC)
			break;
		if(n->class == CEXTERN || n->class == CGLOBL) {
			a->type = D_EXTERN;
			break;
		}
		if(n->class == CAUTO) {
			a->type = D_AUTO;
			break;
		}
		if(n->class == CPARAM) {
			a->type = D_PARAM;
			break;
		}
		goto bad;

	case OCONST:
		if(typefd[n->type->etype]) {
			diag(n, "floating point not supported");
			break;
		}
		a->sym = S;
		a->type = D_CONST;
		a->offset = n->vconst;
		break;

	case OADDR:
		naddr(n->left, a);
		if(a->type == D_INDIR+D_NONE) {
			a->type = D_CONST;
			break;
		}
		if(a->type == D_EXTERN || a->type == D_STATIC ||
		   a->type == D_AUTO || a->type == D_PARAM ||
		   a->type == D_INDIR+D_SP)
			if(a->index == D_NONE) {
				a->index = a->type;
				a->type = D_ADDR;
				break;
			}
		goto bad;

	case OADD:
		if(n->right->op == OCONST) {
			v = n->right->vconst;
			naddr(n->left, a);
		} else
		if(n->left->op == OCONST) {
			v = n->left->vconst;
			naddr(n->right, a);
		} else
			goto bad;
		a->offset += v;
		break;

	}
}

static int
ischar(int et)
{
	return et == TCHAR || et == TUCHAR;
}

static int
islong(int et)
{
	return et == TLONG || et == TULONG;
}

static int
ismem(Node *n)
{
	return n->op == ONAME || n->op == OINDREG || n->op == OIND;
}

void
gmove(Node *f, Node *t)
{
	int ft, tt, a;
	Node nod;

	ft = f->type->etype;
	tt = t->type->etype;
	if(debug['M'])
		print("gop: %O %O[%s],%O[%s]\n", OAS,
			f->op, tnames[ft], t->op, tnames[tt]);
	if(islong(ft) && islong(tt) && f->op == OCONST && ismem(t)) {
		gins(AMOVW, nodconst(f->vconst), t);
		gins(AMOVW, nodconst(f->vconst>>16), t);
		p->to.offset += SZ_INT;
		return;
	}
	if(islong(ft) && islong(tt) && ismem(f) && ismem(t)) {
		regalloc(&nod, &regnode, Z);
		gins(AMOVW, f, &nod);
		gins(AMOVW, &nod, t);
		gins(AMOVW, f, &nod);
		p->from.offset += SZ_INT;
		gins(AMOVW, &nod, t);
		p->to.offset += SZ_INT;
		regfree(&nod);
		return;
	}
	if(typefd[ft] || typefd[tt] || typev[ft] || typev[tt]
	|| islong(ft) || islong(tt)) {
		diag(Z, "%s to %s not supported", tnames[ft], tnames[tt]);
		return;
	}

	/*
	 * load
	 */
	if(ismem(f)) {
		regalloc(&nod, f, t);
		switch(ft) {
		case TCHAR:
			a = ischar(tt)? AMOVB: AMOVBWSX;
			break;
		case TUCHAR:
			a = ischar(tt)? AMOVB: AMOVBWZX;
			break;
		default:
			a = AMOVW;
			break;
		}
		gins(a, f, &nod);
		gmove(&nod, t);
		regfree(&nod);
		return;
	}

	/*
	 * store
	 */
	if(ismem(t)) {
		a = AMOVW;
		if(ischar(tt))
			a = AMOVB;
		if(f->op == OCONST) {
			gins(a, f, t);
			return;
		}
		regalloc(&nod, t, f);
		gmove(f, &nod);
		gins(a, &nod, t);
		regfree(&nod);
		return;
	}

	/*
	 * convert, register to register
	 */
	a = AMOVW;
	if(ischar(ft) && !ischar(tt)) {
		if(f->op == OCONST) {
			f->vconst &= 0xff;
			if(ft == TCHAR && f->vconst & 0x80)
				f->vconst |= ~0xff;
		} else
			a = ft == TCHAR? AMOVBWSX: AMOVBWZX;
	}
	if(a == AMOVW && samaddr(f, t))
		return;
	gins(a, f, t);
}

void
gins(int a, Node *f, Node *t)
{
	nextpc();
	p->as = a;
	if(f != Z)
		naddr(f, &p->from);
	if(t != Z)
		naddr(t, &p->to);
	if(debug['g'])
		print("%P\n", p);
}

/*
 * the source of an operation: a register or a constant,
 * or for the word arithmetic, a word in memory
 */
static int
isrc(int a, Node *n)
{
	if(n->op == OREGISTER || n->op == OCONST)
		return 1;
	if(n->op == OADDR)
		return n->left->op == ONAME
			&& (n->left->class == CEXTERN || n->left->class == CGLOBL
			|| n->left->class == CSTATIC);
	if(n->op == ONAME)
	if(a == ASHLW || a == ASHRW || a == ASARW)
		return 1;	/* zl loads the count into A */
	if(!ismem(n) || ischar(n->type->etype))
		return 0;
	switch(a) {
	case AADDW:
	case ASUBW:
	case AANDW:
	case AORW:
	case AXORW:
	case AMULW:
	case ADIVW:
	case ADIVUW:
	case AMODW:
	case AMODUW:
		return 1;
	}
	return 0;
}

/*
 * a char in a register has an undefined high byte:
 * extend it for the operations that read it
 */
static void
widen(Node *n)
{
	int et;

	et = n->type->etype;
	if(n->op == OREGISTER && ischar(et))
		gins(et == TCHAR? AMOVBWSX: AMOVBWZX, n, n);
}

static void	gcond(int);
static void	gaddr(Node*, Node*);

void
gopcode(int o, Type *ty, Node *f, Node *t)
{
	int a, et, cmp, w;
	Node nod, nod1;

	et = TINT;
	if(ty != T)
		et = ty->etype;
	if(typefd[et] || typev[et] || et == TLONG || et == TULONG) {
		diag(f, "%s %O not supported", tnames[et], o);
		return;
	}
	if(debug['M']) {
		if(f != Z && f->type != T)
			print("gop: %O %O[%s],", o, f->op, tnames[et]);
		else
			print("gop: %O Z,", o);
		if(t != Z && t->type != T)
			print("%O[%s]\n", t->op, tnames[t->type->etype]);
		else
			print("Z\n");
	}
	if(o == OADDR) {
		gaddr(f, t);
		return;
	}
	if(o == OFUNC) {
		gins(ACALL, Z, t);
		return;
	}
	cmp = 0;
	a = AXXX;
	switch(o) {
	case OCOM:
		a = ACOMW;
		break;
	case ONEG:
		a = ANEGW;
		break;
	case OASADD:
	case OADD:
		a = AADDW;
		break;
	case OASSUB:
	case OSUB:
		a = ASUBW;
		break;
	case OASOR:
	case OOR:
		a = AORW;
		break;
	case OASAND:
	case OAND:
		a = AANDW;
		break;
	case OASXOR:
	case OXOR:
		a = AXORW;
		break;
	case OASLSHR:
	case OLSHR:
		a = ASHRW;
		break;
	case OASASHR:
	case OASHR:
		a = ASARW;
		break;
	case OASASHL:
	case OASHL:
		a = ASHLW;
		break;
	case OASMUL:
	case OMUL:
	case OASLMUL:
	case OLMUL:
		a = AMULW;
		break;
	case OASDIV:
	case ODIV:
		a = ADIVW;
		break;
	case OASLDIV:
	case OLDIV:
		a = ADIVUW;
		break;
	case OASMOD:
	case OMOD:
		a = AMODW;
		break;
	case OASLMOD:
	case OLMOD:
		a = AMODUW;
		break;
	case OEQ:
	case ONE:
	case OLT:
	case OLE:
	case OGE:
	case OGT:
	case OLO:
	case OLS:
	case OHS:
	case OHI:
		cmp = 1;
		a = ACMPW;
		if(ischar(et))
			a = ACMPB;
		break;
	}
	if(a == AXXX) {
		diag(Z, "bad in gopcode %O", o);
		return;
	}
	if(f == Z) {
		gins(a, Z, t);
		return;
	}
	if(cmp) {
		/* branch if f o t; CMP t,f sets the flags of f-t */
		if(f->op != OREGISTER) {
			if(t->op != OREGISTER) {
				diag(Z, "bad in gopcode %O", o);
				return;
			}
			nod = *f;
			f = t;
			t = &nod;
			o = invrel[relindex(o)];
		}
		if(isrc(a, t))
			gins(a, t, f);
		else {
			regalloc(&nod1, t, Z);
			gmove(t, &nod1);
			gins(a, &nod1, f);
			regfree(&nod1);
		}
		gcond(o);
		return;
	}

	/* t op= f */
	w = 0;
	if(a == ASHRW || a == ASARW)
		w = ischar(et);
	if(a == ADIVW || a == ADIVUW || a == AMODW || a == AMODUW)
		w = 1;
	if(t->op != OREGISTER) {
		diag(Z, "bad destination in gopcode %O", o);
		return;
	}
	if(w)
		widen(t);
	if(isrc(a, f) && !(w && f->op == OREGISTER && ischar(f->type->etype))) {
		gins(a, f, t);
		return;
	}
	regalloc(&nod1, f, Z);
	gmove(f, &nod1);
	if(w)
		widen(&nod1);
	gins(a, &nod1, t);
	regfree(&nod1);
}

/*
 * nn = &n
 */
static void
gaddr(Node *n, Node *nn)
{
	Adr a;

	a = zprog.from;
	naddr(n, &a);
	switch(a.type) {
	case D_EXTERN:
	case D_STATIC:
	case D_AUTO:
	case D_PARAM:
	case D_INDIR+D_SP:
		gins(AMOVW, Z, nn);
		p->from = a;
		p->from.index = a.type;
		p->from.type = D_ADDR;
		return;
	case D_INDIR+D_NONE:
		gins(AMOVW, nodconst(a.offset), nn);
		return;
	case D_INDIR+D_BC:
	case D_INDIR+D_DE:
	case D_INDIR+D_HL:
		gins(AMOVW, Z, nn);
		p->from.type = a.type - D_INDIR;
		if(a.offset != 0)
			gins(AADDW, nodconst(a.offset), nn);
		return;
	}
	diag(n, "bad in gaddr: %D", &a);
}

int
samaddr(Node *f, Node *t)
{
	if(f->op != t->op)
		return 0;
	switch(f->op) {
	case OREGISTER:
		if(f->reg != t->reg)
			break;
		return 1;
	}
	return 0;
}

void
gbranch(int o)
{
	int a;

	a = AXXX;
	switch(o) {
	case ORETURN:
		a = ARET;
		break;
	case OGOTO:
		a = AJMP;
		break;
	}
	nextpc();
	if(a == AXXX) {
		diag(Z, "bad in gbranch %O",  o);
		nextpc();
	}
	p->as = a;
}

/*
 * a branch on the flags of a compare
 */
static void
gcond(int o)
{
	int a;

	a = AXXX;
	switch(o) {
	case OEQ:	a = AJEQ; break;
	case ONE:	a = AJNE; break;
	case OLT:	a = AJLT; break;
	case OLE:	a = AJLE; break;
	case OGE:	a = AJGE; break;
	case OGT:	a = AJGT; break;
	case OLO:	a = AJCS; break;
	case OLS:	a = AJLS; break;
	case OHS:	a = AJCC; break;
	case OHI:	a = AJHI; break;
	}
	gins(a, Z, Z);
}

void
patch(Prog *op, long pc)
{
	op->to.offset = pc;
	op->to.type = D_BRANCH;
}

void
gpseudo(int a, Sym *s, Node *n)
{
	nextpc();
	p->as = a;
	p->from.type = D_EXTERN;
	p->from.sym = s;
	p->from.scale = (profileflg ? 0 : NOPROF);
	if(s->class == CSTATIC)
		p->from.type = D_STATIC;
	naddr(n, &p->to);
	if(a == ADATA || a == AGLOBL)
		pc--;
}

int
sconst(Node *n)
{
	long v;

	if(n->op == OCONST && !typefd[n->type->etype]) {
		v = n->vconst;
		if(v >= -128 && v < 127)
			return 1;
	}
	return 0;
}

long
exreg(Type*)
{
	return 0;
}

schar	ewidth[NTYPE] =
{
	-1,		/*[TXXX]*/
	SZ_CHAR,	/*[TCHAR]*/
	SZ_CHAR,	/*[TUCHAR]*/
	SZ_SHORT,	/*[TSHORT]*/
	SZ_SHORT,	/*[TUSHORT]*/
	SZ_INT,		/*[TINT]*/
	SZ_INT,		/*[TUINT]*/
	SZ_LONG,	/*[TLONG]*/
	SZ_LONG,	/*[TULONG]*/
	SZ_VLONG,	/*[TVLONG]*/
	SZ_VLONG,	/*[TUVLONG]*/
	SZ_FLOAT,	/*[TFLOAT]*/
	SZ_DOUBLE,	/*[TDOUBLE]*/
	SZ_IND,		/*[TIND]*/
	0,		/*[TFUNC]*/
	-1,		/*[TARRAY]*/
	0,		/*[TVOID]*/
	-1,		/*[TSTRUCT]*/
	-1,		/*[TUNION]*/
	SZ_INT,		/*[TENUM]*/
};

long	ncast[NTYPE] =
{
	0,				/*[TXXX]*/
	BCHAR|BUCHAR,			/*[TCHAR]*/
	BCHAR|BUCHAR,			/*[TUCHAR]*/
	BSHORT|BUSHORT|BINT|BUINT|BIND,	/*[TSHORT]*/
	BSHORT|BUSHORT|BINT|BUINT|BIND,	/*[TUSHORT]*/
	BSHORT|BUSHORT|BINT|BUINT|BIND,	/*[TINT]*/
	BSHORT|BUSHORT|BINT|BUINT|BIND,	/*[TUINT]*/
	BLONG|BULONG,			/*[TLONG]*/
	BLONG|BULONG,			/*[TULONG]*/
	BVLONG|BUVLONG,			/*[TVLONG]*/
	BVLONG|BUVLONG,			/*[TUVLONG]*/
	BFLOAT,				/*[TFLOAT]*/
	BDOUBLE,			/*[TDOUBLE]*/
	BSHORT|BUSHORT|BINT|BUINT|BIND,	/*[TIND]*/
	0,				/*[TFUNC]*/
	0,				/*[TARRAY]*/
	0,				/*[TVOID]*/
	BSTRUCT,			/*[TSTRUCT]*/
	BUNION,				/*[TUNION]*/
	0,				/*[TENUM]*/
};
