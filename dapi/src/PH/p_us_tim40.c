/*
 ***********************************************************************
 *
 *    File Name:    p_us_tim40.c
 *
 *    US English segment durations for the DECtalk 4.99 restoration
 *    (built with -DDT499; included from ph_time1.c in place of p_us_tim.c).
 *
 *    This is the duration rule set of the earlier DECtalk releases that
 *    the restored 4.99 engine uses together with the 4.0 intonation
 *    (inton40/ph_inton40.c, ph_drwt40.c).  It is the same family of rules
 *    as p_us_tim.c, but:
 *      - the speaking rate is clamped to 75..600 here and there is no
 *        "time reference" (rhythm) adjustment at the end of a stress group
 *      - a phrase without any primary-stressed syllable gets one (its last
 *        syllable, or the first syllable of its last polysyllabic word)
 *      - pauses use the older comma/period lengths (12 + [:dv cp],
 *        65 + [:dv pp], 75 for a new paragraph) and no aspiration term
 *      - rule 12 (vowel before postvocalic L) only subtracts 20 ms and the
 *        short-phrase rule (17) adds a fixed increment instead of a percent
 *      - rules 18..24 of the newer code are not used
 *      - allophones above DF are folded onto their nearest base phoneme
 *        before the rules look at them
 *
 ***********************************************************************
 */

/* allophones above DF folded to the phoneme the rules treat them as */
#ifdef TIM30
#define TIM_CP 16
#define TIM_PP 75
#else
#define TIM_CP 12
#define TIM_PP 65
#endif
static const short tim40_fold[5] = { DX, T, CH, LX, R };

static short tim40_phone (short ph)
{
	ph &= 0xff;
	if (ph >= DF && ph < DF + 5)
		return tim40_fold[ph - DF];
	if (ph > DF)
		return SIL;
	return ph;
}

/*
 * Make sure every phrase (run of phonemes between silences) has a
 * primary-stressed syllable that ends a hat pattern: use its last syllable,
 * or the first syllable of its last word if that word is polysyllabic.
 */
static void tim40_default_stress (PDPH_T pDph_t)
{
	int                     n = pDph_t->nallotot;
	int                     start = 0, i, j, k, stressed, hatbegin;

	for (i = 0; i <= n; i++)
	{
		if ((i < n) && ((pDph_t->allophons[i] & 0xff) != SIL))
			continue;
		if (start < i)
		{
			stressed = 0;
			hatbegin = 0;
			for (j = start; j < i; j++)
			{
				if ((pDph_t->allofeats[j] & FSTRESS_1)
					&& (featb[pDph_t->allophons[j] & 0xff] & FSYLL))
					stressed = 1;
				if (pDph_t->allofeats[j] & FHAT_BEGINS)
					hatbegin = 1;
			}
			if (!stressed)
			{
				for (k = i - 1; k >= start; k--)
				{
					if (featb[pDph_t->allophons[k] & 0xff] & FSYLL)
						break;
				}
				if (k >= start)
				{
					if (pDph_t->allofeats[k] & FTYPESYL)
					{
						for (j = k; j >= start; j--)
						{
							if ((featb[pDph_t->allophons[j] & 0xff] & FSYLL)
								&& ((pDph_t->allofeats[j] & FTYPESYL) == FFIRSTSYL))
								break;
						}
						if (j >= start)
							k = j;
					}
					pDph_t->allofeats[k] = (pDph_t->allofeats[k] & ~(FHAT_ENDS | FSTRESS))
						| FHAT_ENDS | FSTRESS_1 | (hatbegin ? 0 : FHAT_BEGINS);
				}
			}
		}
		start = i + 1;
	}
}

void phtiming (LPTTS_HANDLE_T phTTS)
{
	PDPH_T                  pDph_t = phTTS->pPHThreadData;
	PKSD_T                  pKsd_t = phTTS->pKernelShareData;
	PDPHSETTAR_ST           pDphsettar = pDph_t->pSTphsettar;

	short                   emphasissw = FALSE;
	short                   pholas = SIL, struclas = 0, fealas = featb[SIL];
	short                   phonex = SIL, strucnex = 0, feanex = 0;
	short                   prcnt, durinh, durmin, deldur, nphon;
	short                   phocur, phoraw, feacur, feasyllabiccur;
	short                   struccur, strucboucur, strucstresscur;
	short                   dpause, durxx, arg1, arg2, posvoc, psonsw;
	short                   mintmp, shortvp, speech;

	/* Speaking rate (set sprat0, sprat1, sprat2) */
	if (pKsd_t->sprate != pDphsettar->sprlast)
	{
#ifdef TIM30	/* DECtalk 3.0 timing (library "with 3.0 intonation") */
		if (pKsd_t->sprate < 120)
			pKsd_t->sprate = 120;
		else if (pKsd_t->sprate > 350)
			pKsd_t->sprate = 350;
#else
		if (pKsd_t->sprate < 75)
			pKsd_t->sprate = 75;
		else if (pKsd_t->sprate > 600)
			pKsd_t->sprate = 600;
#endif
		pDphsettar->sprlast = pKsd_t->sprate;

		/* Linearize (calibrate) high speaking rates by a fudge */
		if (pKsd_t->sprate > 250)
			pDphsettar->sprat0 = 250 + ((pKsd_t->sprate - 250) >> 1);
		else
			pDphsettar->sprat0 = pKsd_t->sprate;

		/* Effect of speaking rate on additive pauses (sprat1) */
		if (pDphsettar->sprat0 >= 180)
		{
#ifdef TIM30
			arg1 = 400 - pDphsettar->sprat0;
#else
			arg1 = 425 - pDphsettar->sprat0;
#endif
			arg2 = 220;
		}
		else
		{
			arg1 = 300 - pDphsettar->sprat0;
			arg2 = 120;
		}
		if (arg1 <= 0)
			arg1 = 1;
		pDphsettar->sprat1 = muldv (FRAC_ONE, arg1, arg2);

		/* Effect of sp. rate on compressible part of seg dur (sprat2) */
		if (pDphsettar->sprat0 > 180)
		{
			arg1 = 460 - pDphsettar->sprat0;
			if (arg1 <= 0)
				arg1 = 1;
			pDphsettar->sprat2 = muldv (FRAC_ONE, arg1, 280);
		}
		else
		{
			pDphsettar->sprat2 = ((unsigned) pDphsettar->sprat1 + FRAC_ONE) >> 1;
		}
	}
	pDph_t->longcumdur = 0;

	tim40_default_stress (pDph_t);

	if (pDph_t->nallotot <= 0)
	{
		pDph_t->tcumdur = 0;
		return;
	}
	/* Is there anything but silence in this clause? */
	speech = TRUE;
	if ((pDph_t->allophons[0] & 0xff) == SIL)
	{
		speech = FALSE;
		for (nphon = 1; nphon < pDph_t->nallotot; nphon++)
		{
			if ((pDph_t->allophons[nphon] & 0xff) != SIL)
			{
				speech = TRUE;
				break;
			}
		}
	}
	pDph_t->tcumdur = 0;

	/* MAIN LOOP, for each output phoneme */
	for (nphon = 0; nphon < pDph_t->nallotot; nphon++)
	{
		if (nphon > 0)
		{
			pholas = tim40_phone (pDph_t->allophons[nphon - 1]);
			struclas = pDph_t->allofeats[nphon - 1];
			fealas = featb[pDph_t->allophons[nphon - 1] & 0xff];
		}
		phoraw = pDph_t->allophons[nphon] & 0xff;
		phocur = tim40_phone (phoraw);
		if (nphon < (pDph_t->nallotot - 1))
		{
			phonex = tim40_phone (pDph_t->allophons[nphon + 1]);
			strucnex = pDph_t->allofeats[nphon + 1];
			feanex = featb[pDph_t->allophons[nphon + 1] & 0xff];
		}

		/* Use user-specified duration if one exists. */
		if (pDph_t->user_durs[nphon] != 0)
		{
			durxx = mstofr (pDph_t->user_durs[nphon] + 4);
			goto break3;
		}

		/* Rule 1: Pause durations depend on syntax */
		if (phocur == SIL)
		{
#ifdef TIM30
			dpause = NF64MS;
#else
			if (((feanex & FVOICD) && (feanex & FOBST)) || (feanex & FPLOSV))
				dpause = NF7MS;
			else
				dpause = NF15MS;
#endif
			if (nphon >= 2)
			{
				/* Comma: short pause, plus [:dv cp] */
				if ((struclas & FBOUNDARY) == FCBNEXT)
					dpause = pDph_t->compause + TIM_CP;
				/* "." "!" "?": long pause, plus [:dv pp] */
				if ((struclas & FBOUNDARY) & FSENTENDS)
					dpause = pDph_t->perpause + TIM_PP;
			}
			/* Make sentence-initial pause long if this is a new paragraph */
			else if (pDph_t->newparagsw != FALSE)
			{
				dpause = NF480MS;
			}
			/* Effect of speaking rate greatest on pauses */
			dpause = mlsh1 (dpause, pDphsettar->sprat1);
#ifdef TIM30
			if (dpause < 11)
				dpause = NF64MS;
#else
			if (dpause < NF7MS)
				dpause = NF7MS;
#endif
			/* A clause that is nothing but silence gets a single frame */
			durxx = speech ? dpause : NF7MS;
			goto break3;
		}

		struccur = pDph_t->allofeats[nphon];
		strucboucur = struccur & FBOUNDARY;
		feacur = featb[phoraw];
		feasyllabiccur = feacur & FSYLL;
		strucstresscur = struccur & FSTRESS;

		/* Convert inherent and minimum duration in msec to frames. */
		durinh = ((inhdr[phoraw] * 10) + 50) >> 6;
		mintmp = (mindur[phoraw] * 10) + 50;
		durmin = mintmp >> 6;
		deldur = 0;
		prcnt = 128;					   /* Multiplicative constant (128 is 100%) */
		shortvp = (strucboucur < FVPNEXT);

		/* Rule 2: Lengthening of segments in clause-final rime */
		if (strucboucur >= FCBNEXT)
		{
			deldur = NF40MS;
			/* Except for plosives and voiced fricatives */
			if ((feacur & FVOICD) && (feacur & FOBST))
				deldur = NF20MS;
			if (feacur & FPLOSV)
				deldur = 0;
			/* Except for sonor conson [rx, lx] followed by voiceless obst */
			if (((phocur == RX) || (phocur == LX))
				&& ((feanex & FOBST) IS_PLUS) && ((feanex & FVOICD) IS_MINUS))
				deldur = NF15MS;
			/* More lengthening of a vowel if in a short phrase */
			if ((pDph_t->nallotot < 10) && feasyllabiccur && strucstresscur)
				deldur += (NF30MS - (pDph_t->nallotot >> 1));
			/* Less lengthening if next seg is sonorant in same rime */
			if (feanex & FSON1)
				deldur -= NF20MS;
		}
		/* Rule 3: Shortening of non-phrase-final syllabics */
		if (feasyllabiccur && (strucboucur < FVPNEXT))
		{
			if ((strucboucur < FPPNEXT) || (pKsd_t->sprate > 160))
				prcnt = mlsh1 (N70PRCNT, prcnt);
		}

		if (feasyllabiccur)
		{
			/* Rule 4: Shorten syll segs in syll-init and medial positions, */
			/* and in unstressed monosyllables */
			if ((struccur & FTYPESYL) == FMONOSYL)
			{
				if ((strucstresscur & FSTRESS_1) IS_MINUS)
				{
					/* Secondary-stressed 0.85, unstressed 0.7 */
					arg1 = strucstresscur ? N85PRCNT : N70PRCNT;
					prcnt = mlsh1 (arg1, prcnt);
				}
			}
			else
			{
				/* Initial and medial syllables of a word */
				if (strucboucur < FWBNEXT)
					prcnt = mlsh1 (N85PRCNT, prcnt);
				/* Rule 5: Shorten vowels in polysyllabic words */
				prcnt = mlsh1 (N80PRCNT, prcnt);
			}
		}
		/* Rule 6: Shortening of non-word-initial consonants */
		else if ((struccur & FWINITC) IS_MINUS)
		{
			if (((feacur & FOBST) IS_PLUS) && ((feacur & FPLOSV) IS_MINUS)
				&& (strucboucur == FWBNEXT))
				deldur += NF20MS;		   /* word-final fricatives are lengthened */
			else
				prcnt = mlsh1 (N85PRCNT, prcnt);
		}

		/* Rule 7: Shortening of unstressed segs */
		if ((strucstresscur & FSTRESS_1) IS_MINUS)
		{
			if ((durmin < durinh) && ((feacur & FOBST) IS_MINUS))
			{
				if (strucstresscur IS_MINUS)
					durmin = mintmp >> 7;		   /* durmin / 2 */
				else
					durmin -= (mintmp >> 8);	   /* 2-stress: durmin * 3/4 */
			}
			if (feasyllabiccur)
			{
				/* Shorten word - medial syllable more */
				if ((struccur & FTYPESYL) == FMEDIALSYL)
					prcnt = prcnt >> 1;
				else
					prcnt = mlsh1 (N70PRCNT, prcnt);
				/* Special case: Schwa next to a flap or followed by HX */
				if ((phocur == AX) || (phocur == IX))
				{
					if ((pholas == DX) || (phonex == DX) || (phonex == HX))
						deldur += NF25MS;
				}
			}
			else
			{
				/* Extra shortening of w,y,r,l */
				if ((phocur >= W) && (phocur <= LL))
					prcnt = prcnt >> 1;
				else
					prcnt = mlsh1 (N70PRCNT, prcnt);
			}
		}
		/* Penultimate lengthening of stressed syllabic if hat fall f0 gesture */
		else if (feasyllabiccur)
		{
			if ((struccur & FHAT_ENDS) && (strucboucur < FVPNEXT) && (strucboucur > FMBNEXT))
				deldur += NF25MS;
		}

		/* Rule 8: Lengthen each seg of an emphasized syllable, including rime */
		if ((struccur & FWINITC) || (feasyllabiccur && (strucstresscur != FEMPHASIS)))
			emphasissw = FALSE;
		if (strucstresscur == FEMPHASIS)
			emphasissw = TRUE;
		if (emphasissw == TRUE)
		{
			deldur += NF20MS;
			if (feasyllabiccur)
				deldur += NF40MS;
		}

		/* Rule 9: Influence of final conson on vowels and postvoc sonor */
		if (feasyllabiccur
			|| ((phocur >= RX) && (phocur <= NX)
				&& ((struccur & (FSTRESS | FWINITC)) IS_MINUS)
				&& (feanex & FOBST)))
		{
			psonsw = 0;
			arg1 = FRAC_ONE;
			posvoc = SIL;
			/* Determine whether next segment is postvocalic consonant */
			if (((feanex & FSYLL) IS_MINUS) && ((strucnex & (FSTRESS | FWINITC)) IS_MINUS))
			{
				posvoc = phonex;
				/* or a postvoc sonor followed by an obst cons */
				if ((posvoc >= RX) && (posvoc <= NX)
					&& (featb[pDph_t->allophons[nphon + 2] & 0xff] & FOBST)
					&& ((pDph_t->allofeats[nphon + 2] & (FSTRESS | FWINITC)) IS_MINUS))
				{
					psonsw = 1;
					posvoc = tim40_phone (pDph_t->allophons[nphon + 2]);
				}
				if (posvoc != SIL)
				{
					if ((featb[posvoc] & FVOICD) IS_MINUS)
					{
						deldur = deldur - (deldur >> 1);
						/* 0.8 if a voiceless fric, 0.7 if a voiceless plosive */
						arg1 = N80PRCNT;
						if ((featb[posvoc] & FPLOSV) || (posvoc == CH))
							arg1 = N70PRCNT;
					}
					else if (featb[posvoc] & FOBST)
					{
						/* Voiced plosive: 1.2 */
						arg1 = N120PRCNT;
						/* Voiced fricative, add 25 ms to +syl */
						if (((featb[posvoc] & FPLOSV) IS_MINUS) && (posvoc != DX) && feasyllabiccur)
							deldur += NF25MS;
					}
					else if (featb[posvoc] & FNASAL)
					{
						arg1 = N85PRCNT;   /* Nasal, 0.85 */
					}
				}
			}
			/* Attenuate effect if not phrase-final or +syl followed by sonor */
			if (shortvp || (psonsw == 1))
				arg1 = FRAC_HALF + (arg1 >> 1);
			/* Multiply by 0.1 if [nt] is postvocalic cluster (T nonwordinit) */
			if ((phocur == N) && (phonex == T) && ((strucnex & (FWINITC | FSTRESS)) IS_MINUS))
			{
				arg1 = N10PRCNT;
				if ((featb[pDph_t->allophons[nphon + 2] & 0xff] & FSYLL)
					&& ((pDph_t->allofeats[nphon + 2] & FMEDIALSYL) IS_MINUS))
				{
					pDph_t->allophons[nphon + 1] = D;	/* Change to [d] after durs */
					arg1 = N70PRCNT;
				}
			}
			prcnt = mlsh1 (arg1, prcnt);
		}

		if (feasyllabiccur)
		{
			/* Rule 10: Lengthen first vowel of a two vowel sequence */
			if (feanex & FSYLL)
				deldur += NF30MS;
			/* Rule 11: Lengthen word-initial stressed vowel of polysyllabic word */
			if (((struccur & FTYPESYL) == FFIRSTSYL) && (struccur & FSTRESS_1)
				&& ((struclas & FWINITC) IS_MINUS))
				deldur += NF25MS;
			/* Rule 12: Shorten vowels before postvocalic L */
			if (phonex == LX)
				deldur -= NF20MS;
		}
		/* Rule 13: Shorten consonant clusters */
		else if (feacur & FCONSON)
		{
			if ((feanex & FCONSON) && shortvp)
			{
				/* First consonant of a two - consonant sequence: 0.7 */
				arg1 = N70PRCNT;
				arg2 = 0;
				/* Lengthen nasal by 1.5 if next cons is word-init */
				if ((feacur & FNASAL) && (strucnex & FWINITC))
					arg1 = N150PRCNT;
				else
					arg2 = durmin >> 2;	   /* shorter minimum duration in a cluster */
				/* Shorten [S,TH] followed by a plosive or [SH] */
				if ((phocur == S) || (phocur == TH))
				{
					if (feanex & FPLOSV)
						arg1 = FRAC_HALF;
					if (phonex == SH)
					{
						durxx = NF15MS;
						goto break3;
					}
				}
				durmin -= arg2;
				prcnt = mlsh1 (arg1, prcnt);
			}
			if ((fealas & FCONSON) && ((struclas & FBOUNDARY) < FVPNEXT))
			{
				/* Second consonant of a two-consonant sequence: 0.7 */
				arg1 = N70PRCNT;
				durmin -= (durmin >> 2);
				if (feacur & FPLOSV)
				{
					/* Shorten plosive if preceded by [s]: 0.6 */
					if (pholas == S)
						arg1 = N60PRCNT;
					/* Shorten unstr plos if preceded by nasal: 0.1 */
					if ((fealas & FNASAL) && (strucstresscur IS_MINUS))
						arg1 = N10PRCNT;
				}
				prcnt = mlsh1 (arg1, prcnt);
			}
		}

		/* Rule 14: Increase sonor dur if preceding plosive is aspirated */
		if ((feacur & FSON1) && ((fealas & FVOICD) IS_MINUS) && (fealas & FPLOSV))
			deldur += NF20MS;
		/* Rule 15: Increase duration of phrase-initial vowels (following silence) */
		if ((feacur & FVOWEL) && (pholas == SIL))
			deldur += NF20MS;
		/* Rule 16: Increase vowel dur if preceeded by non-nasal sonor conson */
		if ((feacur & FVOWEL) && (fealas & FSON2) && ((fealas & FNASAL) IS_MINUS))
		{
			if (deldur == 0)
				deldur = NF20MS;
		}
		/* Rule 17: More lengthening of segments if in a short phrase */
		if ((pDph_t->nallotot < 10) && (durinh != durmin))
			deldur += (NF30MS - (pDph_t->nallotot >> 1));

#ifdef DFT_SHORT
		/* 4.99 rule 23 (p_us_tim0.c): shorten the segment before a flapped T (writing vs riding).
		   Feb 2023 and pre-July 2026 use N35PRCNT, July 2026 uses 6500. Unconditional, as there. */
#ifndef DFT_PCT
#define DFT_PCT N35PRCNT
#endif
#ifdef DF_AS_T
		if (phonex == T)
#else
		if (phonex == DF)
#endif
			prcnt = mlsh1 (prcnt, DFT_PCT);
#endif
		/* Set duration from durinh, durmin, and percent */
		durxx = prcnt * (durinh - durmin);
		durxx = (durxx >> 7) + durmin;

		/* Effect of speaking rate */
		if ((pDphsettar->sprat0 != 180) && (durxx != 0))
		{
			durxx = mlsh1 (durxx, pDphsettar->sprat2) + 1;	/* Round upwards */
			deldur = mlsh1 (deldur, pDphsettar->sprat1);
		}
		/* Add in rule-governed additive increment to dur */
		durxx += deldur;

#if defined(RHYV) || defined(DXFR)
		/* rhythm variants (build switches): non-user durations only; vowels/syllabics x RHYV%, others x RHYC% */
		if (phocur != SIL)
		{
#ifdef RHYV
			if (featb[phoraw] & FSYLL) durxx = (durxx * RHYV + 50) / 100;
			else durxx = (durxx * RHYC + 50) / 100;
#endif
#ifdef DXFR
			if (phocur == DX) durxx = DXFR;
#endif
		}
#endif
	  break3:
		if (durxx < 0)
			durxx = 0;
		pDph_t->allodurs[nphon] = durxx;	/* Save in array for phonetic comp */
		pDph_t->longcumdur += (durxx * NSAMP_FRAME);	/* Cum dur in waveform samples */
	}
}
