/*
 * rc_adaptation.h
 *
 *  Created on: 2019-8-14
 *      Author: ylz86
 */

#ifndef RC_ADAPTATION_H_
#define RC_ADAPTATION_H_

#include <iostream>
#include <vector>
#include <algorithm>
#include <string>
#include <string.h>
#include <fstream>
#include <map>
#include "eog.h"
#include "../goto-symex/symex_target_equation.h"

using namespace std;

struct event {
	string orig;
	string ssa;
};

struct kernel_event {
	string name;
};

struct rf_order {
	string src;
	string dst;
};

struct kernel_source {
	vector<rf_order> rf_list;
	vector<kernel_event> ke_list;
};

typedef vector<event> eventList;
typedef vector<kernel_source> ksList;
typedef symex_target_equationt::SSA_stept eventt;
typedef std::list<eventt> SSA_stepst;
typedef std::map<symbol_exprt, symex_target_equationt::eq_edge*> choice_symbol_mapt;

class rc_adaptation {
private:
	string m_program_name;		// the name of the program
	symex_target_equationt* m_equation;
	eventList m_current_events;	// the events list of current program
	map<string, exprt> m_event_mapt;
	map<string, exprt> m_rf_mapt;

public:
	rc_adaptation(const string file, symex_target_equationt* equation);

	virtual ~rc_adaptation();

	exprt refinements_generation();

private:
	// read event_list and kernel_source_list from file
	void read_kernel_sources(string file, eventList& event_list, ksList& kernel_source_list);

	// identify common part of previous event list and current event list,
	// index[i] = j if previous[i] corresponds to current[j], otherwise,
	// previous[i] = -1, which means previous[i] is deleted in current program
	void common_part_identify(eventList& previous, vector<int>& index);

	// check if the kernel source ks is valid
	bool valid(vector<int>& index, map<string, unsigned>& var_index, kernel_source& ks);

	// generate a refinement constraint from a kernel source ks
	exprt refinement_generation(vector<int>& index, map<string, unsigned>& var_index, kernel_source& ks);

	void compute_ks_files(vector<string>& ks_files);
	void strip(string& info);
	event ReadEvent(string info);
	void ReadEvents(istream& in, eventList& list);
	void ReadKernelSources(istream& in, ksList& kernel_source_list);
	void compute_events();
	void compute_event_map();
	void compute_rf_map();
};

#endif /* RC_ADAPTATION_H_ */
