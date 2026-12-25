/*
 * rc_adaptation.cpp
 *
 *  Created on: 2019-8-14
 *      Author: ylz86
 */

#include "rc_adaptation.h"
#include <dirent.h>
#include <unistd.h>

rc_adaptation::rc_adaptation(const string file, symex_target_equationt* equation)
{
	m_program_name = file;
	m_equation = equation;
}

rc_adaptation::~rc_adaptation() {
	// TODO Auto-generated destructor stub
}

exprt rc_adaptation::refinements_generation() {

	compute_events();

	compute_event_map();

	compute_rf_map();

	vector<string> previous_ks_files;

	compute_ks_files(previous_ks_files);

	int ks_num = 0, valid_ks_num = 0;

	exprt::operandst refinements_operands;
	for (unsigned m = 0; m < previous_ks_files.size(); m++)
	{
		string file = previous_ks_files[m];

		std::cout << "Read kernel source file: " << file << "\n";

		eventList previous_events;
		ksList previous_kernel_sources;

		read_kernel_sources(file, previous_events, previous_kernel_sources);

		map<string, unsigned> var_index;
		for (unsigned i = 0; i < previous_events.size(); i++)
			var_index[previous_events[i].ssa] = i;

		vector<int> index;
		common_part_identify(previous_events, index);

		for (unsigned i = 0; i < previous_kernel_sources.size(); i++) {
			kernel_source& ks = previous_kernel_sources[i];
			ks_num++;

			if (valid(index, var_index, ks)) {
				exprt refinement = refinement_generation(index, var_index, ks);
				refinements_operands.push_back(refinement);
				valid_ks_num++;
			}
		}
	}
	exprt refinements = sconjunction(refinements_operands);
	std::cout << valid_ks_num << "/" << ks_num << " kernel sources are reused.\n";
	return refinements;
}

void rc_adaptation::compute_ks_files(vector<string>& ks_files)
{
	// obtain the file name from the full name m_program_name
	int pos = m_program_name.size() - 1;
	while(pos >= 0 && m_program_name[pos] != '\/')
		pos--;
	pos++;
	std::string file_name = m_program_name.substr(pos, m_program_name.size() - pos);

	char path[100] = "kernel-source-tmp\/";

	// open directory kernel-source-tmp/
	DIR* dir;
	if ((dir = opendir(path)) == NULL) {
		cerr << "Open dir \"kernel-source-tmp\" error while try to obtain existing kernel source files!\n";
		cerr << "No refinement constraint is reused for regression verification\n";
		return;
	}

	// filter proper files
	struct dirent* ptr;
	while ((ptr=readdir(dir)) != NULL) {
		if (ptr->d_type == 8) {  // file
			string file = string(ptr->d_name);
			if (file.find(file_name) != file.npos) {
				ks_files.push_back(file);
			}
		}
	}
}

event rc_adaptation::ReadEvent(string info)
{
	event e;
	int pos = info.find("@", 0);
	e.orig = info.substr(0, pos);
	e.ssa = info.substr(pos + 1, info.size() - pos - 1);

	return e;
}

void rc_adaptation::strip(string& info)
{
	for (int k = info.size() - 1; k >= 0; k--)
	{
		if (info[k] == '\n' || info[k] == '\r')
			info[k] = '\0';
		else
			break;
	}
}

void rc_adaptation::ReadEvents(istream& in, eventList& list)
{
	int cnt;
	in >> cnt;
	for (int i = 0; i < cnt; i++)
	{
		string info;
		in >> info;
		strip(info);
		list.push_back(ReadEvent(info));
	}
}

void rc_adaptation::ReadKernelSources(istream& in, ksList& kernel_source_list)
{
	int cnt;
	in >> cnt;
	for (int i = 0; i < cnt; i++) {
		kernel_source ks;
		char c;
		while (true) {
			in >> c;
			if (c == '$') {
				rf_order rf;
				in >> rf.src >> rf.dst;
				ks.rf_list.push_back(rf);
			}
			else if (c == '@') {
				kernel_event e;
				in >> e.name;
				ks.ke_list.push_back(e);
			}
			else {
				break;
			}
		}
		kernel_source_list.push_back(ks);
	}
}

void rc_adaptation::read_kernel_sources(string file, eventList& event_list, ksList& kernel_source_list)
{
	file = "kernel-source-tmp\/" + file;
	ifstream in(file.data(), ios::in);

	ReadEvents(in, event_list);

	ReadKernelSources(in, kernel_source_list);

	in.close();
}

void rc_adaptation::common_part_identify(eventList& previous, vector<int>& index)
{
	int la = previous.size(), lb = m_current_events.size();
	int N = max(la, lb) + 1;
	int** dp = new int*[N];
	for (int i = 0; i < N; i++)
		dp[i] = new int[N];
	for (int i = 0; i < N; i++)
		for (int j = 0; j < N; j++)
			dp[i][j] = 0;

	for (int i = 1; i <= la; i++)
	{
		for (int j = 1; j <= lb; j++)
		{
			if (previous[i-1].orig == m_current_events[j-1].orig)
				dp[i][j] = dp[i-1][j-1] + 1;
			else
				dp[i][j] = max(dp[i-1][j], dp[i][j-1]);
		}
	}

	int i = la, j = lb;
	while(dp[i][j])
	{
		if (dp[i][j] == dp[i-1][j])
		{
			i--;
			index.push_back(-1);
		}
		else if (dp[i][j] == dp[i][j-1])
			j--;
		else if (dp[i][j] > dp[i-1][j-1])
		{
			i--, j--;
			index.push_back(j);
		}
	}
	for (i = 0; i < la / 2; i++)
	{
		int tmp = index[i];
		index[i] = index[la - 1 - i];
		index[la - 1 - i] = tmp;
	}
}

bool rc_adaptation::valid(vector<int>& index, map<string, unsigned>& var_index, kernel_source& ks)
{
	for (unsigned i = 0; i < ks.ke_list.size(); i++) {
		if (index[var_index[ks.ke_list[i].name]] == -1)
			return false;
	}

	for (unsigned i = 0; i < ks.rf_list.size(); i++) {
		if (index[var_index[ks.rf_list[i].src]] == -1 || index[var_index[ks.rf_list[i].dst]] == -1)
			return false;
	}

	return true;
}

exprt rc_adaptation::refinement_generation(vector<int>& index, map<string, unsigned>& var_index, kernel_source& ks)
{
	exprt::operandst refinement_operands;
	for (unsigned i = 0; i < ks.ke_list.size(); i++) {
		int id = index[var_index[ks.ke_list[i].name]];
		string event_name = m_current_events[id].ssa;
		refinement_operands.push_back(not_exprt(m_event_mapt[event_name]));
	}

	for (unsigned i = 0; i < ks.rf_list.size(); i++) {
		int id_src = index[var_index[ks.rf_list[i].src]];
		int id_dst = index[var_index[ks.rf_list[i].dst]];

		string src_name = m_current_events[id_src].ssa;
		string dst_name = m_current_events[id_dst].ssa;

		string rf_name = src_name + "&" + dst_name;

		refinement_operands.push_back(not_exprt(m_rf_mapt[rf_name]));
	}

	exprt refinement = sdisjunction(refinement_operands);
	return refinement;
}

void rc_adaptation::compute_events()
{
    for(SSA_stepst::const_iterator
	  it=m_equation->SSA_steps.begin();
	  it!=m_equation->SSA_steps.end(); it++)
    {
    	if((it->is_shared_write() || it->is_shared_read()) && it->is_program_var())
    	{
    		string orig, ssa;

    		orig = "#thread_" + integer2string(it->source.thread_nr);

        	if (it->is_shared_write())
        		orig += "#write";
        	else if (it->is_shared_read())
        		orig += "#read";
        	else
        		orig += "#NULL";

        	orig += "#" + id2string(it->get_address());

        	ssa = id2string(it->ssa_lhs.get_identifier());

        	event n;
        	n.orig = orig;
        	n.ssa = ssa;

        	m_current_events.push_back(n);
    	}
    }
}

void rc_adaptation::compute_event_map()
{
	for(SSA_stepst::iterator
	  it=m_equation->SSA_steps.begin();
	  it!=m_equation->SSA_steps.end(); it++)
	{
		if((it->is_shared_write() || it->is_shared_read()) && it->is_program_var())
		{
			string event_name = id2string(it->ssa_lhs.get_identifier());
			m_event_mapt[event_name] = it->guard_symbol;
		}
	}
}

void rc_adaptation::compute_rf_map()
{
	for (choice_symbol_mapt::iterator
		it = m_equation->choice_symbol_map.begin();
		it != m_equation->choice_symbol_map.end(); it++)
	{
		symbol_exprt choice = it->first;
		symex_target_equationt::eq_edge* e = it->second;
		string src_name = id2string(e->m_src->ssa_lhs.get_identifier());
		string dst_name = id2string(e->m_dst->ssa_lhs.get_identifier());

		string rf_name = src_name + "&" + dst_name;

		m_rf_mapt[rf_name] = choice;
	}
}
