// frame_align.cpp - functions whose 1-byte char temps add up to an odd
// frame size. The JS backend reads ints on the stack as 4-byte words
// relative to reg_sp, so every frame must be a multiple of 4 bytes.
#include <stdio.h>

// 16-bit little-endian samples from a byte buffer, as sound/filter.cpp does
int Sample(char* buf, int bp)
{
	int v=((unsigned char)buf[bp+1]<<8)+(unsigned char)buf[bp];
	if(v>=32768)v=v-65536;
	return v;
}

// several casts, each with its own 1-byte temp, in one function
int Mix(int a, int b, int c)
{
	int x=((char)a<<8)+(char)b;
	int y=((unsigned char)b<<8)+(unsigned char)c;
	int z=((char)c<<8)+(unsigned char)a;
	return x+y+z;
}

int main()
{
	char buf[8];
	buf[0]=0x34; buf[1]=0x12;
	buf[2]=0xF0; buf[3]=0xFF;
	buf[4]=0x00; buf[5]=0x80;
	buf[6]=0xFF; buf[7]=0x7F;
	for(int i=0;i<8;i+=2)
		printf("%d ",Sample(buf,i));
	printf("\n");
	int bp=0;
	int l=((unsigned char)buf[bp+1]<<8)+(unsigned char)buf[bp];
	int r=((unsigned char)buf[bp+3]<<8)+(unsigned char)buf[bp+2];
	if(l>=32768)l=l-65536;
	if(r>=32768)r=r-65536;
	printf("%d %d\n",l,r);
	printf("%d %d\n",Mix(0x41,0x42,0x43),Mix(200,150,250));
	return 0;
}
