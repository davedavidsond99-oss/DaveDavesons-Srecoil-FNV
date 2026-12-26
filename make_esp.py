# Davesons Srecoil - recoil and weapon handling for Fallout: New Vegas
# Copyright (C) 2026 DaveDaveson1
#
# This program is free software: you can redistribute it and/or modify it under the terms of the
# GNU General Public License as published by the Free Software Foundation, version 3 of the License.
# It comes with NO WARRANTY, to the extent permitted by law. See LICENSE.txt for the full text.
# SPDX-License-Identifier: GPL-3.0-only

# Generates Srecoil.esp: the Point Shooter perk, a hidden one that turns the game's own wobble off, and the Pip-Boy Laser Module with its note
import struct,sys
P=struct.pack
sub=lambda t,d:t+P('<H',len(d))+d
rec=lambda t,fid,d:t+P('<IIIIHH',len(d),0,0x01000000|fid,0,15,0)+d
def grp(t,rs):b=b''.join(rs);return b'GRUP'+P('<I',24+len(b))+t+P('<III',0,0,0)+b
z=lambda s:s.encode('cp1252')+b'\0'
perk=rec(b'PERK',0x800,sub(b'EDID',z('SrecoilPointShooter'))+sub(b'FULL',z('Point Shooter'))
 +sub(b'DESC',z("You've burned through enough ammo to know where the next round is headed without looking down the sights. When firing from the hip, a small box shows where your shots will go."))
 +sub(b'ICON',z('Interface\\Icons\\PipboyImages\\Perks\\Perk_Sniper.dds'))
 +sub(b'CTDA',P('<IfIIIII',0x60,5.0,495,6,0,0,0))+sub(b'DATA',bytes([0,4,1,1,0])))
# the same effect as the chem Steady: no gun wobble. The mod gives and takes this one by itself, and it never shows in a menu
steady=rec(b'PERK',0x801,sub(b'EDID',z('SrecoilNoWobble'))+sub(b'FULL',z('Srecoil: no game wobble'))+sub(b'DESC',z(''))
 +sub(b'DATA',bytes([0,0,1,0,1]))+sub(b'PRKE',bytes([2,0,0]))+sub(b'DATA',bytes([0x22,1,2]))+sub(b'EPFT',b'\x01')+sub(b'EPFD',P('<f',0.0))+sub(b'PRKF',b''))
# the Pip-Boy laser module, worn on the right hand. It sits in the third spare apparel slot, so gloves stay on
# takes up no slot, so the game never draws it when worn: Laser.gek hangs lasermodule.nif on the hand
GROUND='Srecoil\\lasermodule_ground.nif'
# the note its maker left beside it, in the REPCONN headquarters
NOTE='''Notes for the 9 o'clock meeting.

Calm yourself, you're only showing off a tiny little box that would cost way too much to develop after all. Tell them it could be used for the military, Carl loves the military, I'm sure he'll be onboard for it. Just hook it up to your Pip-Boy and point it with your hand. Oh right, I didn't finish that strap for it, ah whatever, just use a piece of tape for now. Try to get Mr. Isley onboard for it too, if I can get both Carl and Isley onboard that raise is practically guaranteed.

This thing uses so much power, I tried to use it with the flashlight and the damn Pip-Boy blew a fuse!

I just need to finish putting the back panel on and-

[The note cuts off]'''
module=rec(b'ARMO',0x802,sub(b'EDID',z('SrecoilLaserModule'))+sub(b'OBND',P('<6h',-2,-3,-1,2,3,1))+sub(b'FULL',z('Pip-Boy Laser Module'))
 +sub(b'BMDT',P('<IB3x',0,0))+sub(b'MOD2',z(GROUND))
 +sub(b'ICON',z('Srecoil\\module_icon.dds'))+sub(b'MOD4',z(GROUND))
 +sub(b'ETYP',P('<i',9))+sub(b'DATA',P('<iif',2500,100,1.0))+sub(b'DNAM',P('<hHf4x',0,0,0.0)))
note=rec(b'NOTE',0x803,sub(b'EDID',z('SrecoilLaserNote'))+sub(b'OBND',P('<6h',-8,-7,-1,8,8,1))+sub(b'FULL',z('Torn Presentation Notes'))
 +sub(b'MODL',z('Srecoil\\note.nif'))+sub(b'DATA',b'\x01')+sub(b'TNAM',z(NOTE.replace('\n','\r\n'))))
placed=rec(b'GLOB',0x804,sub(b'EDID',z('SrecoilModulePlaced'))+sub(b'FNAM',b'f')+sub(b'FLTV',P('<f',0.0))) # 1 once both are in the world of this save
# the values the scripts and the plugin share, with what the plugin starts with
GLOB=[
	(0,'vActive',0.0),
	(1,'vWeight',3.0),
	(2,'vKick',60.0),
	(9,'vSway',0.25),
	(11,'vBullets',1.0),
	(14,'vPistol',0.0),
	(15,'vView',1.0),
	(16,'vBob',1.0),
	(17,'vScale',1.0),
	(18,'vSteady',1.0),
	(19,'vFreeze',0.0),
	(20,'oYaw',0.0),
	(21,'oPitch',0.0),
	(24,'oPivot',0.0),
	(25,'oHook',0.0),
	(26,'oShots',0.0),
	(27,'oWasZ',0.0),
	(28,'oWasX',0.0),
	(29,'oNowZ',0.0),
	(30,'oNowX',0.0),
	(31,'oFOV',0.0),
	(32,'oAim',0.0),
	(33,'oEyeX',0.0),
	(34,'oEyeY',0.0),
	(35,'oEyeZ',0.0),
	(36,'oErr',0.0),
	(38,'oWrist',0.0),
	(40,'oLate',0.0),
	(41,'oHopUp',0.0),
	(42,'oHopTip',0.0),
	(43,'oHopLeft',0.0),
	(44,'oHopSeen',0.0),
	(45,'oAction',0.0),
	(46,'oThrow',0.0),
	(47,'oSeenFar',0.0),
	(48,'oSeenTip',0.0),
	(49,'oSeenFrames',0.0),
	(50,'oSeenMoved',0.0),
	(51,'oSight',0.0),
	(52,'oGunAhead',0.0),
	(53,'oGunBelow',0.0),
	(54,'oSightAhead',0.0),
	(55,'oSightOff',0.0),
	(56,'oBreath',0.0),
	(57,'oHolding',0.0),
	(59,'vNewGun',0.0),
	(60,'vRise',1.0),
	(61,'vSide',1.0),
	(62,'vTwist',1.0),
	(63,'vBack',1.0),
	(64,'vSettle',1.0),
	(65,'vViewReturn',0.33),
	(66,'vHip',1.0),
	(67,'vAimed',1.0),
	(68,'vPistols',1.0),
	(69,'vLongGuns',1.0),
	(70,'vLagHipBy',1.0),
	(71,'vLagAimBy',1.0),
	(72,'vSwayBy',1.0),
	(73,'vMomentum',1.0),
	(74,'vHold',0.0),
	(75,'vBreathTime',0.0),
	(76,'vBreathRest',6.0),
	(77,'vBreathSteady',1.0),
	(78,'vBreathTired',1.6),
	(79,'vSightLong',0.0),
	(80,'vSightPistol',0.0),
	(81,'vSightUp',0.0),
	(82,'oMarkX',0.0),
	(83,'oMarkY',0.0),
	(84,'vBeam',1.0),
	(85,'oBeams',0.0),
	(86,'oBeamAxis',0.0),
	(87,'oBeamTurned',0.0),
	(88,'vKeepFlip',1.0),
	(89,'oFlip',0.0),
	(90,'vGunListed',0.0),
	(91,'vGunRaise',0.0),
	(92,'vGunRight',0.0),
	(93,'vUntrained',0.0),
	(94,'oFront',0.0),
	(95,'oFrontUp',0.0),
	(96,'oFrontRight',0.0),
	(97,'oFrontFar',0.0),
	(98,'vGunRise',1.0),
	(99,'vGunSide',1.0),
	(100,'vGunBack',1.0),
	(101,'vGunSettle',1.0),
	(102,'vGunView',1.0),
	(103,'vGunSway',1.0),
	(104,'vGunOwn',0.0),
	(105,'oScoped',0.0),
	(106,'vScopeSpread',0.0),
	(107,'vBreathTick',0.0),
	(108,'vPoints',0.0),
	(109,'vPointsPer',0.0),
	(110,'oPointsUsed',0.0),
	(111,'oPointsKept',0.0),
	(112,'oWobble',0.0),
	(114,'oVersionJIP',0.0),
	(115,'oVersionJohnnyGuitar',0.0),
	(116,'oVersionShowOff',0.0),
	(117,'oVersionUIO',0.0),
	(118,'vTune',0.0),
	(119,'vGunShiftRight',0.0),
	(120,'vGunShiftUp',0.0),
	(121,'vBoxRight',0.0),
	(122,'vBoxUp',0.0),
	(123,'vListRaise',0.0),
	(124,'vListRight',0.0),
	(125,'vLaser',0.0),
	(126,'vLaserRange',2100.0),
	(127,'vLaserBeam',1.0),
	(128,'vLaserSize',1.0),
	(129,'oLaserFar',0.0),
	(130,'oLaserState',0.0),
	(131,'oLaserOff',0.0),
	(132,'vLaserWorn',0.0),
	(133,'vLaserDotSee',1.0),
	(134,'vLaserBeamSee',0.5),
	(135,'oLaserFrom',0.0),
	(136,'vLaserGun',0.0),
	(137,'vLampRight',0.0),
	(138,'vLampUp',0.0),
	(139,'vLampFwd',0.0),
	(140,'oModule',0.0),
]
globs=[rec(b'GLOB',0x900+n,sub(b'EDID',z('Srecoil_'+name))+sub(b'FNAM',b'f')+sub(b'FLTV',P('<f',v))) for n,name,v in GLOB]
hd=sub(b'HEDR',P('<fII',1.34,9+len(globs),0xA00))+sub(b'CNAM',z('Davesons Srecoil'))+sub(b'SNAM',z('Davesons Srecoil: the Point Shooter perk and the Pip-Boy Laser Module'))+sub(b'MAST',z('FalloutNV.esm'))+sub(b'DATA',bytes(8))
open(sys.argv[1] if len(sys.argv)>1 else 'Srecoil.esp','wb').write(b'TES4'+P('<IIIIHH',len(hd),0,0,0,15,0)+hd+grp(b'GLOB',[placed]+globs)+grp(b'ARMO',[module])+grp(b'NOTE',[note])+grp(b'PERK',[perk,steady]))
