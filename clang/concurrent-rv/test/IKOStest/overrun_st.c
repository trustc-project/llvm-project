
#include "__RVC_Array_Monitor.h"
#define ok  4
#define error  5

void overrun_st_001()
{
    char buf[5];
    buf[ok] = 1;
    buf[error] = 1; /*Tool should detect this line as error*/ /*ERROR: buffer overrun */
}

void overrun_st_002()
{
    int buf[5] = {1, 2, 3, 4, 5};
    buf[ok] = 1;
    buf[error] = 1; /*Tool should detect this line as error*/ /*ERROR: buffer overrun */
}

void overrun_st_003()
{
    int buf[6];
    buf[2] = 1;
    buf[3] = 1; 
}

void overrun_st_004()
{
    int buf1[6];
    buf1[0] = 1;;
    int x = ok+1;
    buf1[x] = 2;
    buf1[3] = 3;
    buf1[4] = 4;
    buf1[ok] = 10;
    buf1[error+1] = 1; /*Tool should detect this line as error*/ /*ERROR: buffer overrun */
}

int vflag = 888;
void overrun_st_main()
{
    //scanf("%d",&vflag);
    if (vflag == 1 || vflag == 888)
    {
        overrun_st_001();
    }

    if (vflag == 2 || vflag == 888)
    {
        overrun_st_002();
    }

    if (vflag == 3 || vflag == 888)
    {
        overrun_st_003();
    }

    if (vflag == 4 || vflag == 888)
    {
        overrun_st_004();
    }
}

int main()
{
    overrun_st_main();
    return 0;
}
