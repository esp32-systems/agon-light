#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the AGON in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

import os,time
from control import *

NAME = "the AGON"
GREETING = "AGONCONTROL"
HAS = "turbo sound network profile regs load type joy"
REGISTERS = [ "AF","BC","DE","HL","IX","IY","SPL","SPS","PC","MB","ADL" ]
REGISTER_ROW = 11
FLAGS = ("AF","SZ5H3PNC")
ADDRESS_DIGITS = 6
JOYSTICK = { "up":1,"down":2,"left":4,"right":8,"a":16,"b":32 }
START_WORD = "PROGRAM"
START_DIRECTORY = "/mos"
LOAD_AT = None

def CardFolder(link,storage):
    """The folder that is the Agon's card : all of the storage, or its own."""
    if link.Command("SET","CARD") == "1": return ""
    for folder in ("/software/agon-light","/software/agon-light/card") if storage.Exists("/software/agon-light") else ("/card",):
        if not storage.Exists(folder): storage.MakeDirectory(folder)
    return folder

@Command("try <local>","copy a file from the PC to the card, and start it","media",(1,1))
def Try(link,storage,words,args):
    name = CardFolder(link,storage) + "/try" + os.path.splitext(words[0])[1].lower()
    Put(storage,words[0],name)
    link.Command("PROGRAM",Name(name),timeout = 60)

def TypeBytes(text):
    return text.replace("\\n","\r").encode("latin-1")

def WaitTyped(link,timeout = 60):
    end = time.time() + timeout
    while link.Command("TYPING") == "1":
        if time.time() > end: raise ControlError("Nothing is taking what is typed")
        time.sleep(0.05)

@Command("start [name | -]","what program is in, or start one that is on the card","media",(0,1))
def Start(link,storage,words,args):
    ShowIn("program",Text(link.Command("PROGRAM",*[ Given(w) for w in words ],timeout = 60)))

@Command("set <card|arrows|keyboard> [n]","card (1 : all of the storage), arrows (1 : they are a joystick too), keyboard (its layout)",words = (1,2))
def SetCommand(link,storage,words,args):
    print(int(link.Command("SET",words[0].upper(),*["{0:X}".format(int(w)) for w in words[1:]]),16))
