#include "yambex_master.h"
/* RID register meanings and UART parameters belong to the product. */
int exampleRidRead(MbMaster *master,MbMasterEndpoint *endpoint,uint32_t now_us)
{
    MbMasterRequest request={3,999,15,NULL,0};
    endpoint->master=master;endpoint->response_timeout_us=30000;
    return mbMasterStart(master,endpoint,&request,now_us);
}
