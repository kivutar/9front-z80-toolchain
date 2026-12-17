#define	NSYM	50
#define	NSNAME	8
#define NOPROF	(1<<0)
#define DUPOK	(1<<1)
#define RODATA	(1<<2)

/*
 * z80.
 * the operand order is the plan 9 one: source, then destination.
 * the instructions that the z80 lacks, such as MOVW between two
 * pairs, or ANDW, are made by the linker out of several, with A
 * and IY as scratch; MULW, DIVW... call _mulw, _divw... with HL
 * and DE, and keep BC, DE and HL but the result.
 */
enum	as
{
	AXXX,

	AADCB,
	AADCW,
	AADDB,
	AADDW,
	AANDB,
	AANDW,
	ABIT,
	ABYTE,
	ACALL,
	ACCF,
	ACMPB,
	ACMPW,
	ACOMB,
	ACOMW,
	ACPD,
	ACPDR,
	ACPI,
	ACPIR,
	ADAA,
	ADATA,
	ADECB,
	ADECW,
	ADI,
	ADIVUW,
	ADIVW,
	ADJNZ,
	AEI,
	AEND,
	AEXAF,
	AEXX,
	AGLOBL,
	AHALT,
	AHISTORY,
	AIM,
	AINB,
	AINCB,
	AINCW,
	AIND,
	AINDR,
	AINI,
	AINIR,
	AJCC,
	AJCS,
	AJEQ,
	AJGE,
	AJGT,
	AJHI,
	AJLE,
	AJLS,
	AJLT,
	AJMI,
	AJMP,
	AJNE,
	AJPE,
	AJPL,
	AJPO,
	ALDD,
	ALDDR,
	ALDI,
	ALDIR,
	AMOVB,
	AMOVBWSX,
	AMOVBWZX,
	AMODUW,
	AMODW,
	AMOVW,
	AMULW,
	ANAME,
	ANEGB,
	ANEGW,
	ANOP,
	AORB,
	AORW,
	AOTDR,
	AOTIR,
	AOUTB,
	AOUTD,
	AOUTI,
	APOPW,
	APUSHW,
	ARES,
	ARET,
	ARETI,
	ARETN,
	ARLA,
	ARLB,
	ARLCA,
	ARLCB,
	ARLD,
	ARRA,
	ARRB,
	ARRCA,
	ARRCB,
	ARRD,
	ARST,
	ASARB,
	ASARW,
	ASBCB,
	ASBCW,
	ASCF,
	ASET,
	ASHLB,
	ASHLW,
	ASHRB,
	ASHRW,
	ASIGNAME,
	ASUBB,
	ASUBW,
	ATEXT,
	AWORD,
	AXCHGW,
	AXORB,
	AXORW,

	ALAST
};

enum
{
	D_A		= 0,
	D_B,
	D_C,
	D_D,
	D_E,
	D_H,
	D_L,
	D_I,
	D_R,

	D_AF,
	D_BC,
	D_DE,
	D_HL,
	D_SP,
	D_IX,
	D_IY,

	D_NONE		= 20,

	D_BRANCH,
	D_EXTERN,
	D_STATIC,
	D_AUTO,
	D_PARAM,
	D_CONST,
	D_FCONST,
	D_SCONST,
	D_ADDR,

	D_FILE,
	D_FILE1,

	D_INDIR,	/* additive */

	D_SIZE		= D_INDIR+D_INDIR,	/* zl internal */

	T_TYPE		= 1<<0,
	T_INDEX		= 1<<1,
	T_OFFSET	= 1<<2,
	T_FCONST	= 1<<3,
	T_SYM		= 1<<4,
	T_SCONST	= 1<<5,

	REGARG		= -1,
	REGRET		= D_HL,
	REGSP		= D_SP,
};

/*
 * this is the ranlib header
 */
#define	SYMDEF	"__.SYMDEF"

/*
 * this is the simulated IEEE floating point
 */
typedef	struct	ieee	Ieee;
struct	ieee
{
	long	l;	/* contains ls-man	0xffffffff */
	long	h;	/* contains sign	0x80000000
				    exp		0x7ff00000
				    ms-man	0x000fffff */
};
