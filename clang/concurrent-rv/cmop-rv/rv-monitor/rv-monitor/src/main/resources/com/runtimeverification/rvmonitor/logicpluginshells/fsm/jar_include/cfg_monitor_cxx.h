
typedef struct list{
  int current_index;
  int length;
  __RV_tag_monitor **data;
} __RV_list;

static trace* __RV_new_trace(int size)
{
  trace *ret = (trace *) malloc(sizeof(trace));
  ret->current = 0;
  ret->length = size;
  ret->tra = (char*) malloc(sizeof(char) * size);
  strcpy(ret->tra,"");
  return ret;
}

static void trace_append(trace*trace_has,const char*now_event,char *loc)
{
  const char* at=" at ";
  const char* space=" \n|\n";
  if(trace_has->length<=trace_has->current+strlen(now_event)+strlen(at)+strlen(space)+strlen(loc)+10)
  {
    trace_has->length+=1000;
    char *new_trace=(char*)malloc(sizeof(char)*trace_has->length);
    new_trace=strcpy(new_trace,trace_has->tra);
    free(trace_has->tra);
    trace_has->tra=new_trace;
  }

  trace_has->tra=strcat(trace_has->tra,now_event);
  trace_has->tra=strcat(trace_has->tra,at);
  trace_has->tra=strcat(trace_has->tra,loc);
  trace_has->tra=strcat(trace_has->tra,space);
  trace_has->current+=strlen(at)+strlen(space)+strlen(now_event)+strlen(loc);

}

static __RV_list *monitors = NULL;

static void __RV_delete_RV_list(__RV_list *list){
  if(list == NULL) return;
  free(list->data);
  free(list);
}

static __RV_list *__RV_new_RV_list(int size){
  __RV_list *ret = (__RV_list *) malloc(sizeof(__RV_list));
  ret->current_index = 0;
  ret->length = size;
  ret->data = (__RV_tag_monitor **) malloc(sizeof(__RV_tag_monitor *) * size);
  return ret;
}



static void __RV_append(__RV_list *list, __RV_tag_monitor *elem){
  if(list->current_index >= list->length) {
    int i;
    __RV_tag_monitor **tmp
       = (__RV_tag_monitor **) malloc(sizeof(__RV_tag_monitor *) * list->length * 2);
    for(i = 0; i < list->length; ++i){
      tmp[i] = list->data[i];
    }
    list->length *= 2;
    free(list->data);
    list->data = tmp;
  }
  list->data[(list->current_index)++] = elem;
}

static __RV_monitor *__RV_find(__RV_list *list, par_com *tag);


void defineTo(par_com*p1,par_com*p2)
{
    __RV_monitor *m=__RV_find(monitors,p2);
    __RV_tag_monitor *m1=__RV_new_RV_tag_monitor(p1,m->__RVC_state);
    m1->monitor->Trace=__RV_new_trace(m->Trace->length);
    m1->monitor->Trace->tra=strcpy(m1->monitor->Trace->tra,m->Trace->tra);
    __RV_append(monitors,m1);
}

void try_monitor_clone(par_com *p)
{
    int current_size=monitors->current_index;
    for(int i=0;i<current_size;i++)
    {
        if(iscombine(monitors->data[i]->key,p))
        {
            par_com* p2=combine(p,monitors->data[i]->key);
            if(__RV_find(monitors,p2)==NULL)
                defineTo(p2,monitors->data[i]->key);
            else
                free(p2);
        }
    }
}