| Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE)
| CEMPLAY - lecture d'echantillons sur le YM2149 (ST sans son DMA)
| Routine d'interruption Timer A d'apres "simple and slow ym dac interrupt" de tIn/newline
| (depot miniupnp/AtariST, ym_digit/replays/ym_tos_slow.s), traduite en syntaxe GNU.
| - compatible TOS : sauve ses registres, fin d'interruption logicielle (ISRA)
| - l'anneau fait 64 Ko et est aligne sur 64 Ko : on ne sauve que le mot bas du pointeur

	.text
	.even
	.globl	_ym_timera
_ym_timera:
	movem.l	%d0/%a0-%a1,-(%sp)
	lea	_ym_play_ptr,%a0
	move.l	(%a0)+,%a1		| pointeur de lecture
	moveq	#0,%d0
	move.b	(%a1)+,%d0		| echantillon (signe, vu comme index 0..255)
	move.w	%a1,-2(%a0)		| mot bas seulement = rebouclage sur 64 Ko
	lsl.w	#3,%d0
	add.l	%d0,%a0			| table juste apres le pointeur
	movea.w	#0xfa0f,%a1		| = $FFFFFA0F (ISRA)
	move.l	(%a0)+,%d0
	movep.l	%d0,-29199(%a1)		| $FF8800 : registres 8 et 9
	move.w	(%a0)+,%d0
	movep.w	%d0,-29199(%a1)		| registre 10
	bclr	#5,(%a1)		| fin d'interruption Timer A
	movem.l	(%sp)+,%d0/%a0-%a1
	rte

	.data
	.even
	.globl	_ym_play_ptr
_ym_play_ptr:
	.long	0
_ym_table:
	.include "ymtab.inc"
