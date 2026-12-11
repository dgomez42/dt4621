/* DECtalk 4.99 (GitHub) US duration rules (us_phtiming from ph_timng.c/p_us_tim*.c of one commit),
 * on the 4.60 phoneme numbering; sung/user durations skip the speaking-rate scaling (DEC, not Fonix). */
#define TIM_inh(p) (inhdr[(p)&0xff])
#define TIM_min(p) (mindur[(p)&0xff])
void phtiming (LPTTS_HANDLE_T phTTS)
{
 short psonsw = 0, posvoc = 0;
 PDPH_T pDph_t = phTTS->pPHThreadData;
 PKSD_T pKsd_t = phTTS->pKernelShareData;
 PDPHSETTAR_ST pDphsettar = pDph_t->pSTphsettar;
 short stcnt = 0;
 short syldur = 0;
 short ncnt = 0;
 short endcnt = 0;
 short vowcnt = 0;
 short adjust = 0;
 short emphasissw = 0;
 short pholas = 0;
 short struclas = 0;
 short fealas = (featb[(0)&0xff]);
 short prcnt = 0, durinh = 0, durmin = 0, deldur = 0, nphon = 0;
 short phocur = 0, feacur = 0, feasyllabiccur = 0;
 short struccur = 0, strucboucur = 0, strucstresscur = 0;
 short dpause = 0;
 short arg1,arg2;
 short minsize;
 init_timing (phTTS);
 pDph_t->tcumdur =0;
 for (nphon = 0; nphon < pDph_t->nallotot; nphon++)
 {
  if (nphon > 0)
  {
   pholas = pDph_t->allophons[nphon - 1];
   struclas = pDph_t->allofeats[nphon - 1];
   fealas = (featb[(pholas)&0xff]);
  }
  phocur = pDph_t->allophons[nphon];
  struccur = pDph_t->allofeats[nphon];
  strucboucur = struccur & 0740;
  feacur = (featb[(phocur)&0xff]);
  feasyllabiccur = feacur & 0000001;
  strucstresscur = struccur & 03;
  if (nphon < (pDph_t->nallotot - 1))
  {
   pDphsettar->phonex_timing = pDph_t->allophons[nphon + 1];
   pDphsettar->strucnex = pDph_t->allofeats[nphon + 1];
   pDphsettar->feanex = (featb[(pDphsettar->phonex_timing)&0xff]);
  }
  if((struccur & 03) !=0)
  {
   pDphsettar->numstresses++;
  }
  if (pDph_t->user_durs[nphon] != 0)
  {
   pDphsettar->durxx = mstofr (pDph_t->user_durs[nphon] + 4);
   goto break3;
  }
  durinh = ((TIM_inh(phocur) * 10) + 50) >> 6;
  durmin = ((TIM_min(phocur) * 10) + 50) >> 6;
  deldur = 0;
  prcnt = 128;
  if (phocur == 0)
  {
   if (((pDphsettar->feanex & 0000002) && (pDphsettar->feanex & 0000040)) || (pDphsettar->feanex & 0000100))
    dpause = 1;
   else
    dpause = 0;
   pDph_t->asperation = (pDph_t->asperation - 500) / 10;
   if (nphon > 1)
   {
    if ((struclas & 0740) == 0340)
    {
     if (pDph_t->asperation > (8))
      pDph_t->asperation = (8);
     else if (pDph_t->asperation < (-4));
     pDph_t->asperation = (-4);
     dpause = 16 + pDph_t->compause + pDph_t->asperation;
    }
    if (((struclas & 0740) & 0400) !=0)
    {
     if (pDph_t->asperation > (20))
      pDph_t->asperation = (20);
     else if (pDph_t->asperation < (-10));
     pDph_t->asperation = (-10);
     dpause = 94 + pDph_t->perpause + pDph_t->asperation;
    }
   }
   else if (pDph_t->newparagsw != 0)
   {
    dpause = 94;
   }
   pDph_t->asperation = 0;
   arg1 = dpause;
   arg2 = pDphsettar->sprat1;
   dpause = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
   if (dpause < 1)
    dpause = 1;
   pDphsettar->durxx = dpause;
   durinh = pDphsettar->durxx;
   durmin = pDphsettar->durxx;
   goto break3;
  }
  if (strucboucur >= 0340)
  {
   deldur = 6;
   if (((feacur & 0000002) !=0)
    && ((feacur & 0000040) !=0))
   {
    deldur = 3;
   }
   if ((feacur & 0000100) !=0)
   {
    deldur = 0;
   }
   if (((phocur == 29) || (phocur == 30))
    && ((pDphsettar->feanex & 0000040) !=0)
    && ((pDphsettar->feanex & 0000002) ==0))
   {
    deldur = 2;
   }
   if ((pDph_t->nallotot < 10)
    && (feasyllabiccur !=0)
    && (strucstresscur !=0))
   {
    deldur += (5 - (pDph_t->nallotot >> 1));
   }
   if ((pDphsettar->feanex & 0000010) !=0)
   {
    deldur -= 3;
   }
  }
  if (feasyllabiccur !=0)
  {
   if (((strucboucur < 0240) && (pKsd_t->sprate > 160))
    || (strucboucur < 0200))
   {
    arg1 = 11469;
    arg2 = prcnt;
    prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
   }
  }
  if (feasyllabiccur !=0)
  {
   if (((strucstresscur & 01) ==0)
    && ((struccur & 030) == 000))
   {
    arg1 = 13927;
    if (strucstresscur ==0)
    {
     arg1 = 11469;
    }
    arg2 = prcnt;
    prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
   }
   else if (((struccur & 030) != 000)
      && (strucboucur < 0140))
   {
    arg1 = 13927;
    if ((struccur & 030) > 010)
    {
     arg1 = 13927;
    }
    arg2 = prcnt;
    prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
   }
   if ((struccur & 030) != 000)
   {
    arg1 = prcnt;
    arg2 = 13108;
    prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
   }
  }
  if ((feasyllabiccur ==0) && ((struccur & 04) ==0))
  {
   if (((feacur & 0000040) !=0)
    && ((feacur & 0000100) ==0)
    && ((struccur & 0740) == 0140))
   {
    deldur += 3;
   }
   else
   {
    arg1 = prcnt;
    arg2 = 13927;
    prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
   }
  }
  if ((strucstresscur & 01) ==0)
  {
   if ((durmin < durinh) && ((feacur & 0000040) ==0))
   {
    if (strucstresscur ==0)
    {
     durmin = durmin >> 1;
    }
    else
    {
     durmin -= (durmin >> 2);
    }
   }
   if (feasyllabiccur !=0)
   {
    if ((struccur & 030) == 020)
    {
     prcnt = prcnt >> 1;
    }
    else
    {
     arg1 = prcnt;
     arg2 = 11469;
     prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
    }
    if ((phocur == 17) || (phocur == 18))
    {
     if ((pholas == 51) || (pDphsettar->phonex_timing == 51) || (pDphsettar->phonex_timing == 28))
     {
      deldur += 4;
     }
    }
   }
   else
   {
    if ((phocur >= 24) && (phocur <= 27))
    {
     prcnt = prcnt >> 1;
    }
    else
    {
     arg1 = prcnt;
     arg2 = 11469;
     prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
    }
   }
  }
  else
  {
   if (feasyllabiccur !=0)
   {
    if (((struccur & 02000) !=0)
     && (strucboucur < 0240)
     && (strucboucur > 0100))
    {
     deldur = deldur + 4;
    }
   }
  }
  if (((struccur & 04) !=0)
   || ((feasyllabiccur !=0) && (strucstresscur != 03)))
  {
   emphasissw = 0;
  }
  if (strucstresscur == 03)
  {
   emphasissw = 1;
  }
  if (emphasissw == 1)
  {
   deldur = deldur + 3;
   if (feasyllabiccur !=0)
    deldur = deldur + 6;
  }
  psonsw = 0;
  arg1 = 16384;
  posvoc = 0;
  if ((feasyllabiccur !=0)
   || ((phocur >= 29) && (phocur <= 33)
    && ((struccur & (03 | 04)) ==0)
    && ((pDphsettar->feanex & 0000040) !=0)))
  {
   if (((pDphsettar->feanex & 0000001) ==0)
    && ((pDphsettar->strucnex & (03 | 04)) ==0))
   {
    posvoc = pDphsettar->phonex_timing;
    if (((posvoc >= 29) && (posvoc <= 33))
     && (((featb[(pDph_t->allophons[nphon + 2])&0xff]) & 0000040) !=0)
     && ((pDph_t->allofeats[nphon + 2] & (03 | 04)) ==0))
    {
     psonsw = 1;
     posvoc = pDph_t->allophons[nphon + 2];
    }
    if (posvoc != 0)
    {
     if (((featb[(posvoc)&0xff]) & 0000002) ==0)
     {
      deldur = deldur - (deldur >> 1);
      arg1 = 13108;
      if ((((featb[(posvoc)&0xff]) & 0000100) !=0)
       || (posvoc == 54))
      {
       arg1 = 11469;
      }
      if ((strucstresscur == 01) &&
       ((phocur != 5) || ((struccur & 030) == 000)))
      {
       arg1 = 8192;
      }
     }
     else
     {
      if (((featb[(posvoc)&0xff]) & 0000040) !=0)
      {
       arg1 = 19661;
       if ((((featb[(posvoc)&0xff]) & 0000100) ==0)
        && (posvoc != 51)
        && ((feacur & 0000001) !=0))
       {
        deldur = deldur + 4;
       }
      }
      else if (((featb[(posvoc)&0xff]) & 0000200) !=0)
      {
       arg1 = 13927;
      }
     }
    }
   }
   if ((strucboucur < 0240) || (psonsw == 1))
   {
    arg1 = 8192 + (arg1 >> 1);
   }
   if (((phocur == 32) && (pDphsettar->phonex_timing == 47))
    && ((pDphsettar->strucnex & (04 | 03)) ==0))
   {
    arg1 = 1638;
    if ((((featb[(pDph_t->allophons[nphon + 2])&0xff]) & 0000001) !=0)
     && ((pDph_t->allofeats[nphon + 2] & 020) ==0))
    {
     pDph_t->allophons[nphon + 1] = 48;
     arg1 = 11469;
    }
   }
   arg2 = prcnt;
   prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
   if (arg1 != 16384);
  }
  if (feasyllabiccur !=0)
  {
   if ((pDphsettar->feanex & 0000001) !=0)
   {
    deldur = deldur + 5;
   }
   if (((struccur & 030) == 010)
    && ((struccur & 01) !=0)
    && ((struclas & 04) ==0))
   {
    deldur += 4;
   }
   if (pDphsettar->phonex_timing == 30)
   {
    deldur -= 3;
   }
  }
  else
  {
   if ((feacur & 0000400) !=0)
   {
    if (((pDphsettar->feanex & 0000400) !=0)
     && (strucboucur < 0240))
    {
     arg1 = 11469;
     if (((feacur & 0000200) !=0)
      && ((pDphsettar->strucnex & 04) !=0))
     {
      arg1 = 24576;
     }
     else
      durmin -= (durmin >> 2);
     if ((phocur == 41) || (phocur == 39))
     {
      if ((pDphsettar->feanex & 0000100) !=0)
      {
       arg1 = 8192;
      }
      if (pDphsettar->phonex_timing == 43)
      {
       pDphsettar->durxx = 2;
       goto break3;
      }
     }
     arg2 = prcnt;
     prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
    }
    if (((fealas & 0000400) !=0)
     && ((struclas & 0740) < 0240))
    {
     arg1 = 11469;
     durmin -= (durmin >> 2);
     if ((feacur & 0000100) !=0)
     {
      if (pholas == 41)
      {
       arg1 = 9831;
      }
      if ((fealas & 0000200) !=0)
      {
       if (strucstresscur ==0)
        arg1 = 1638;
      }
     }
     arg2 = prcnt;
     prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
    }
   }
  }
  if ((feacur & 0000010) !=0)
  {
   if (((fealas & 0000002) ==0)
    && ((fealas & 0000100) !=0))
   {
    deldur = deldur + 3;
   }
  }
  if ((feacur & 0000004) !=0)
  {
   if (pholas == 0)
   {
    deldur = deldur + 3;
   }
  }
  if ((feacur & 0000004) !=0)
  {
   if (((fealas & 0002000) !=0)
    && ((fealas & 0000200) ==0))
   {
    if (deldur == 0)
     deldur = 3;
   }
  }
  if ((pDph_t->nallotot < 10) && (durinh != durmin))
  {
   prcnt = 120;
  }
  if ((phocur == 39) && ((struccur & 030) == 000) &&
                                 (strucboucur >= 0140) &&
                                 (strucstresscur == 0))
  {
   arg1 = prcnt;
   arg2 = 9831;
   prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
  }
  if ((phocur == 1) && ((struccur & 0740) > 0100) &&
   (strucstresscur == 0) &&
   ((struccur & 030) == 000))
  {
   arg1 = prcnt;
   arg2 = 24576;
   prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
  }
  if (((feacur & 0000100) !=0) &&
   ((fealas & 0000100) !=0) &&
   ((pDphsettar->feanex & 0000040) !=0) &&
   (strucboucur > 0100))
  {
   durmin = durmin >> 1;
   arg1 = prcnt;
   arg2 = 4096;
   prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
  }
  if (pDphsettar->phonex_timing == 56)
  {
   arg1 = prcnt;
   arg2 = 6500;
   prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
  }
  if ((pDphsettar->feanex & 0000100) !=0 && (feacur & 0000400) !=0)
  {
   arg1 = prcnt;
   arg2 = 8192;
   durmin = durmin >> 1;
   prcnt = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
  }
  pDphsettar->strucstressprev = strucstresscur;
  pDphsettar->durxx = (prcnt * (durinh - durmin)) >> 7;
  pDphsettar->durxx += durmin;
  if(phocur == 53 && pKsd_t->sprate< 75)
   pDphsettar->durxx = 1+((80-pKsd_t->sprate) );
  if ((pDphsettar->sprat0 != 180) && (pDphsettar->durxx != 0))
  {
   arg1 = pDphsettar->durxx;
   arg2 = pDphsettar->sprat2;
   pDphsettar->durxx = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) ) + 1;
   arg1 = deldur;
   arg2 = pDphsettar->sprat1;
   deldur = (S16)(((S32)((S32)(arg1) * (S32)(arg2))) >> ((S32)14) );
  }
  pDphsettar->durxx = pDphsettar->durxx + deldur;
 break3: ;

 if (pDphsettar->durxx < 0 )
  pDphsettar->durxx=1;
  if (pDph_t->allophons[nphon] != 0)
  {
   syldur += pDphsettar->durxx;
  }
  if ((feacur & 0000020) !=0 && pDph_t->allophons[nphon] != 0)
  {
   vowcnt++;
  }
  if ((((struccur & 03000000) == 03000000) && nphon != 0 || nphon == pDph_t->nallotot - 2))
  {
   switch (vowcnt)
   {
   case 1:
    adjust = (pDph_t->timeref - (syldur >> 1));
    break;
   case 2:
    adjust = ((pDph_t->timeref - (syldur >> 1)) >> 1);
    break;
   case 3:
    adjust = ((pDph_t->timeref - (syldur >> 1)) >> 3) * 3;
    break;
   case 4:
    adjust = ((pDph_t->timeref - (syldur >> 1)) >> 2);
    break;
   case 5:
    adjust = ((pDph_t->timeref - (syldur >> 1)) >> 3);
    break;
   default:
    adjust = ((pDph_t->timeref - (syldur >> 1)) >> 4);
    break;
   }
  if (pDphsettar->sprat0 <= 250)
   {
   adjust=0;
   }
  else if(pDphsettar->sprat0 >= 325)
   adjust=adjust>>1;
  else if(pDphsettar->sprat0 >= 250)
   adjust=adjust>>2;
   if (pDph_t->user_durs[nphon] != 0 || pDph_t->f0mode == 4)
   {
    adjust = 0;
   }
   for (endcnt = nphon; stcnt - (endcnt); endcnt--)
   {
    if( pDph_t->allophons[endcnt] <= 7 && pDph_t->allophons[endcnt] >0)
    {
     pDph_t->allodurs[endcnt] += adjust;
     if (pDph_t->allodurs[endcnt] <=6)
      pDph_t->allodurs[endcnt]=6;
     ncnt++;
    }
   }
   ncnt = 0;
   stcnt = nphon;
   syldur = 0;
   vowcnt = 0;
  }
  if (71 == 128)
   pDphsettar->durxx = (pDphsettar->durxx >> 1);
  if (pDphsettar->durxx <= 0)
   pDphsettar->durxx = 1;
  pDph_t->allodurs[nphon] = pDphsettar->durxx;
  if(0 /* typing mode off */)
  {
   minsize= 30/(pDph_t->nallotot-1);
   if (minsize < 6)
    minsize=6;
   if((feacur & 0000020) !=0 && phocur != 0)
    pDph_t->allodurs[nphon]= minsize;
   else
   {
    if(pDph_t->allophons[nphon] == 41)
      pDph_t->allodurs[nphon]=5;
     else
      pDph_t->allodurs[nphon]=1;
   }
  }
  pDph_t->longcumdur += (pDphsettar->durxx * 71);
 }
}
