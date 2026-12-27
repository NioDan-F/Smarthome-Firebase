"""Run from repo root with Python 3 and a C++11 compiler (CXX)."""
import os
from pathlib import Path
import subprocess
import tempfile

esp = Path('[ino]-esp32_main.ino').read_text(encoding='utf8')
stm = Path('[c]-Stm32_main.c').read_text(encoding='utf8')
enroll = Path('[ino]-Collect_ID.ino').read_text(encoding='utf8')
source = r'''
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#define __DMB() ((void)0)
struct Input {
    long ids[6];
    int index;
    bool available() { return true; }
    long parseInt() { assert(index < 6); return ids[index++]; }
} Serial = {{257,-1,0,128,127,1},0};
'''
source += enroll[enroll.index('uint8_t readnumber'):enroll.index('void loop()')]
source += esp[esp.index('static bool validControl'):esp.index('void loop()')]
source += stm[stm.index('#define QUEUE_SIZE'):stm.index('void delay_1us')]
source += r'''
int gas1=0, gas2=20, gas3=99, opens, huart1;
char str[30];
#define HAL_GPIO_WritePin(port,pin,value) ((void)0)
void OpenDOOR(){ ++opens; }
void CloseDOOR(){}
void OpenGATE(){}
void CloseGATE(){}
int sent;
void HAL_UART_Transmit(int*,uint8_t *msg,uint16_t n,int){
    assert(n==9 && !memcmp(msg,"00,20,99\n",9));
    ++sent;
}
'''
source += stm[stm.index('static void handleCommand'):stm.index('int main(void)')]
source += r'''
void feed(const char *s){ while(*s) receiveByte(*s++); }
int main(){
    assert(readnumber()==127 && Serial.index==5);
    assert(readnumber()==1);
    char control[]="0-0-0-0-0-0";
    for(int mask=0;mask<64;++mask){
        for(int j=0;j<6;++j) control[2*j]='0'+((mask>>j)&1);
        assert(validControl(control,11));
    }
    for(int j=0;j<11;++j){
        char old=control[j]; control[j]='X';
        assert(!validControl(control,11));
        control[j]=old;
    }
    assert(!validControl(control,10) && !validControl(control,12));
    int g[3]={};
    assert(parseGas(" 1, 2,99",8,g) && g[0]==1 && g[1]==2 && g[2]==99);
    assert(parseGas("00,21,98",8,g));
    assert(!parseGas("12,34,5x",8,g) && !parseGas("00:11:22",8,g));
    assert(!parseGas("01,02,3",7,g) && g[0]==0 && g[1]==21 && g[2]==98);
    char cmd[16];
    feed("OpenDOOR");
    assert(!takeCommand(cmd));
    feed("\r\nCHECK\nxOpenDOOR\nOpenDOORx\n");
    feed("01234567890123456789OpenDOOR\nOpenDOOR");
    receiveByte(0); feed("\n");
    while(takeCommand(cmd)) handleCommand(cmd);
    assert(opens==1 && sent==1);
    for(int round=0;round<10;++round){
        for(int i=0;i<15;++i){ char buf[16]; sprintf(buf,"%d\n",i); feed(buf); }
        feed("overflow\n");
        for(int i=0;i<15;++i){ char buf[16]; sprintf(buf,"%d",i);
            assert(takeCommand(cmd) && !strcmp(cmd,buf)); }
        assert(!takeCommand(cmd));
    }
    assert(droppedCommands==10);
    puts("Firmware host tests passed");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp)/'test.cpp'
    exe = Path(tmp)/'test.exe'
    src.write_text(source, encoding='utf8')
    compiler = [os.environ.get('CXX','c++')]
    if Path(compiler[0]).stem == 'zig':
        compiler.append('c++')
    subprocess.run(compiler + ['-std=c++11','-Wall','-Werror',str(src),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
