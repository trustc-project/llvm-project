#include <assert.h>
#include"__RVC_AS_Monitor.h"
//#include<stdbool.h>
#define AFL_SERVER 19
typedef struct monitor{
	int RVC_state=0;
	std::vector<std::pair<std::string,char*>> Trace;
	bool isComplete=false;
	int RVC_AS_fail=0;
	void* key=NULL;
} __RV_monitor;



int isMatch=0;
int monitorNums=0;
int monitorSteps=0;
bool printFirst=true;
struct key_KeyHash {
	std::size_t operator()(const void* ptr) const {
		return reinterpret_cast<size_t>(ptr);
	}
};
struct key_Equal {
	bool operator()(const void* lhs, const void* rhs) const {
		return lhs==rhs;
	}
};
static std::unordered_map<void*, std::vector<__RV_monitor*>*, key_KeyHash, key_Equal> *key_map;
bool isCombine(void* key, __RV_monitor* pM)
{
	if(pM->key!=key&&pM->key!=NULL&&key!=NULL)
		return false;
	if((pM->key==NULL||key==NULL))
		return false;
	if((key!=NULL&&pM->key!=key))
		return true;
	return false;
}
bool isInclusion(void* key, __RV_monitor* pM)
{
	if(pM->key!=key&&key!=NULL)
		return false;
	return true;
}
bool isUseful(void* key, __RV_monitor* pM, bool inclusion)
{
	if(inclusion)
		return isCombine(key, pM);
	else
		return isInclusion(key, pM);
}
std::vector<__RV_monitor*> results;
void* lastKey=NULL;
void getMonitors(void* key, std::vector<__RV_monitor*>* results, bool inclusion)
{
	if(key_map==NULL)
	{
				key_map=new std::unordered_map<void*, std::vector<__RV_monitor*>*, key_KeyHash, key_Equal> ;
	}
	if(key!=NULL)
	{
			if(key==lastKey)
		 return;
	results->clear();
auto iter=key_map->find(key);
		if(iter!=key_map->end())
		{
			auto key_vec=(*iter).second;
			for(auto monitor:*key_vec)
			{
				if(isUseful(key, monitor, inclusion))
				{
					results->push_back(monitor);
				}
			}
		}
	}
	if(!results->empty())		lastKey=key;
}
void combineMonitor(__RV_monitor* cloneMonitor,__RV_monitor* targetMonitor)
{
	if(cloneMonitor->key!=NULL)
		targetMonitor->key=cloneMonitor->key;
}
void updateMap(__RV_monitor* pM)
{
	if(pM->key!=NULL)
	{
		auto iter=key_map->find(pM->key);
	if(pM->key==lastKey)
		lastKey=NULL;
		monitorNums++;
		if(iter!=key_map->end())
		{
			iter->second->push_back(pM);
		}
		else
		{
			auto temp=new std::vector<__RV_monitor*>;
			temp->push_back(pM);
			(*key_map)[pM->key]=temp;
		}
	}
}
void try_to_clone(void* key, std::vector<__RV_monitor*>* res)
{
	for(auto monitor:*res)
	{
		if(isCombine(key, monitor))
		{
			auto pM=new __RV_monitor;
			pM->Trace=monitor->Trace;
			pM->RVC_state=monitor->RVC_state;
			pM->key=key;
			pM->RVC_AS_fail=monitor->RVC_AS_fail;
			combineMonitor(monitor,pM);
			if(pM->key!=NULL)
				pM->isComplete=true;
			updateMap(pM);
		}
	}
}
void printOut(__RV_monitor* monitor)
{
if(printFirst){
printFirst=false;
std::cout<<"======================================"<<std::endl;}
	if(monitor->key!=NULL)
		std::cout<<"key address:"<<monitor->key<<std::endl;
	for(auto path:monitor->Trace)
	{
		std::cout<<path.first<<" "<<path.second<<std::endl;
		std::cout<<"|"<<std::endl;
	}
}
void defineNew(void* key)
{
	auto pM=new __RV_monitor;
	pM->RVC_state=0;
	pM->key=key;
	pM->RVC_AS_fail=0;
	if(pM->key!=NULL)
		pM->isComplete=true;
	updateMap(pM);
}


void
__RVC_AS_reset(__RV_monitor *pM)
{
	if(pM != NULL){
		pM->RVC_state = 0;
		pM->Trace.clear();
	}
}

static int __RVC_AS_ENDPROG[] = {2, -1,-1,};
static int __RVC_AS_ASSIGNX[] = {1, -1,-1,};
static int __RVC_AS_ASSIGNY[] = {-1,0, -1,};

void
RVC_dump(){
return;
}
void
__RVC_AS_Assignx(void* key,char* loc)
{
	if(loc==NULL||key==NULL)
	{
		return;
	}
					{}
	getMonitors(key,&results,false);
	if(results.empty()){
		defineNew(key);
		getMonitors(key,&results,false);
	}
	if(results.empty()){
		return;
}
	for(auto monitor:results){
		if(monitor->RVC_state>=0){
			monitorSteps++;
			int old_state2=monitor->RVC_state;
			monitor->RVC_state = __RVC_AS_ASSIGNX[monitor->RVC_state];
			if(old_state2!=monitor->RVC_state) {
				std::string eventname="Assignx";
				monitor->Trace.push_back(std::move(std::pair<std::string ,char*>(eventname,loc)));
			}
					monitor->RVC_AS_fail = monitor->RVC_state ==-1;
			if(monitor->RVC_AS_fail) {
				printOut(monitor);
				std::cout<<"V"<<std::endl;
				{
		printf("The number of assignments to x and y does not match\n");
		__RVC_AS_reset(monitor);
	}
			}
		}
	}
}
void
__RVC_AS_Assigny(void* key,char* loc)
{
	if(loc==NULL||key==NULL)
	{
		return;
	}
					{}
	getMonitors(key,&results,false);
	if(results.empty()){
		defineNew(key);
		getMonitors(key,&results,false);
	}
	if(results.empty()){
		return;
}
	for(auto monitor:results){
		if(monitor->RVC_state>=0){
			monitorSteps++;
			int old_state2=monitor->RVC_state;
			monitor->RVC_state = __RVC_AS_ASSIGNY[monitor->RVC_state];
			if(old_state2!=monitor->RVC_state) {
				std::string eventname="Assigny";
				monitor->Trace.push_back(std::move(std::pair<std::string ,char*>(eventname,loc)));
			}
					monitor->RVC_AS_fail = monitor->RVC_state ==-1;
			if(monitor->RVC_AS_fail) {
				printOut(monitor);
				std::cout<<"V"<<std::endl;
				{
		printf("The number of assignments to x and y does not match\n");
		__RVC_AS_reset(monitor);
	}
			}
		}
	}
}
void
__RVC_AS_endProg(char *loc)
{
	if(key_map==NULL)
	 return;
	for(auto pairs:*key_map)
	{
		for(auto monitor:*pairs.second)
		{
			if(monitor->isComplete)
			{
				if (monitor->RVC_state >= 0) {
					monitorSteps++;
					{}
					int old_state2 = monitor->RVC_state;
					monitor->RVC_state = __RVC_AS_ENDPROG[monitor->RVC_state];
					if(old_state2!=monitor->RVC_state) {
						std::string eventname="endProg";
						monitor->Trace.push_back(std::move(std::pair<std::string ,char*>(eventname,loc)));
					}
							monitor->RVC_AS_fail = monitor->RVC_state ==-1;
					if(monitor->RVC_AS_fail) {
						printOut(monitor);
						std::cout<<"V"<<std::endl;
						{
		printf("The number of assignments to x and y does not match\n");
		__RVC_AS_reset(monitor);
	}
					}
				}
			}
		}
	}
}


