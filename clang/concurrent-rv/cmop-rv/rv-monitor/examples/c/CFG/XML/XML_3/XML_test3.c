#include <stdlib.h>
#include <stdio.h>
#include "__RVC_XML3_Monitor.h"

int main(void) {

    /*__RVC_XML_xmlL();
    __RVC_XML_xmlL();
    __RVC_XML_xmlR();
    __RVC_XML_xmlR();
    __RVC_XML_xmlR();*/

    char *s;

     __RVC_XML3_xmlL(s,"15");
     __RVC_XML3_xmlR(s,"16");

    __RVC_XML3_xmlL(s+4,"17");
    __RVC_XML3_xmlL(s+4,"18");
    __RVC_XML3_xmlR(s+4,"19");
    __RVC_XML3_xmlR(s+4,"20");
    __RVC_XML3_xmlR(s+4,"21");

     __RVC_XML3_xmlR(s,"22");


}