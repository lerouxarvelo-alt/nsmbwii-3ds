"""Check the merged boss-room input against the user's local originals.

Run with the project's course/ and tiles/ packages on PYTHONPATH and
the same NSMBW_STAGE and NSMB2_ROMFS as the builder.
"""
from struct import unpack_from
from unittest import TestCase, main

import gold
import larry_room
import tilepacks
import wii


class LarryRoom(TestCase):
    def setUp(self):
        donor=gold.load_gold(gold.COURSES/'7-16.sarc')
        self.parts=gold.blocks(donor['course/course3.bin'])
        self.key='course/course2'
        self.out={}

    def test_port(self):
        before=self.parts.copy()
        larry_room.apply(self.parts,self.out,self.key)
        self.assertEqual(gold.names(self.parts[0]),['J_Chika',tilepacks.NAMES['Pa1_shiro_boss1'],'',''])
        actors=list(wii.rows(self.parts[7],24,larry_room.FF))
        self.assertEqual([unpack_from('<3H',row) for row in actors],
                         [(141,744,480),(30,480,480),(216,464,432),(216,848,432)])
        self.assertEqual([unpack_from('<H',self.parts[8],i)[0]
                          for i in range(0,len(self.parts[8]),4)],[30,141,216])
        self.assertEqual([i for i in range(len(self.parts)) if before[i]!=self.parts[i]],[0,7,8])
        self.assertEqual(set(self.out),{self.key+'_bgdatL1.bin',self.key+'_bgdatL2.bin'})
        for layer,source in larry_room.geometry().items():
            rows=list(wii.rows(self.out[self.key+f'_bgdatL{layer}.bin'],16,b'\xff\xff'))
            self.assertEqual([unpack_from('<5H',r) for r in rows],source)
            self.assertTrue(all(0<=x<x+w<=79 and y>0 and h>0 for _,x,y,w,h in source))
            if layer==1:
                self.assertIn((1,31,33,22,2),source)
                for _,x,y,w,h in source:
                    self.assertFalse(x<53 and x+w>31 and y<33 and y+h>27)

    def test_reject(self):
        with self.assertRaises(ValueError):larry_room.apply(self.parts,self.out,'course/course1')
        self.parts[7]=self.parts[7][24:]
        with self.assertRaises(ValueError):larry_room.apply(self.parts,self.out,self.key)
        self.assertFalse(self.out)


if __name__=='__main__':main()
