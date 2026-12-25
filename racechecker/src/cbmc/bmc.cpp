/*******************************************************************\

Module: Symbolic Execution of ANSI-C

Author: Daniel Kroening, kroening@kroening.com

\*******************************************************************/

#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <cstdlib>
#include <list>

#include <util/string2int.h>
#include <util/i2string.h>
#include <util/source_location.h>
#include <util/time_stopping.h>
#include <util/message_stream.h>

#include <langapi/mode.h>
#include <langapi/languages.h>
#include <langapi/language_util.h>

#include <ansi-c/ansi_c_language.h>

#include <goto-programs/xml_goto_trace.h>

#include <goto-symex/build_goto_trace.h>
#include <goto-symex/slice.h>
#include <goto-symex/slice_by_trace.h>
#include <goto-symex/memory_model_sc.h>

#include "bmc.h"
#include "bv_cbmc.h"
#include "pthread_race.h"
#include <time.h>
#include <util/semaphore.h>

/*******************************************************************\

Function: bmct::do_unwind_module

  Inputs:

 Outputs:

 Purpose:

\*******************************************************************/

void bmct::do_unwind_module(
	decision_proceduret &decision_procedure)
{
}

/*******************************************************************\

Function: bmct::error_trace

  Inputs:

 Outputs:

 Purpose:

\*******************************************************************/

void bmct::error_trace(const prop_convt &prop_conv)
{
	status() << "Building error trace" << eom;

	goto_tracet goto_trace;
	build_goto_trace(equation, prop_conv, ns, goto_trace);

#if 0
  if(options.get_option("vcd")!="")
  {
    if(options.get_option("vcd")=="-")
      output_vcd(ns, goto_trace, std::cout);
    else
    {
      std::ofstream out(options.get_option("vcd").c_str());
      output_vcd(ns, goto_trace, out);
    }
  }
#endif

	std::ofstream output;
	switch (ui)
	{
	case ui_message_handlert::PLAIN:
		std::cout << "\n"
				  << "Counterexample:" << "\n";
		show_goto_trace(std::cout, ns, goto_trace);

		// write into counterexample.witness
		output.open("witness.graphml", std::ios::app);
		output << "\n"
			   << "Counterexample:" << "\n";
		show_goto_trace(output, ns, goto_trace);
		output.close();

		break;

	case ui_message_handlert::XML_UI:
	{
		xmlt xml;
		convert(ns, goto_trace, xml);
		std::cout << xml << "\n";
	}
	break;

	default:
		assert(false);
	}

	const std::string graphml = options.get_option("graphml-cex");
	if (!graphml.empty())
	{
#if 0
    cfg_baset<empty_cfg_nodet> cfg;
    assert(gf_ptr);
    cfg(*gf_ptr);
#endif

		graphmlt cex_graph;
#if 0
    convert(ns, goto_trace, cfg, cex_graph);
#else
		convert(ns, goto_trace, cex_graph);
#endif

		if (graphml == "-")
			write_graphml(cex_graph, std::cout);
		else
		{
			std::ofstream out(graphml.c_str());
			write_graphml(cex_graph, out);
		}
	}
}

/*******************************************************************\

Function: bmct::do_conversion

  Inputs:

 Outputs:

 Purpose:

\*******************************************************************/

void bmct::do_conversion(prop_convt &prop_conv)
{
	// convert HDL
	do_unwind_module(prop_conv);

	// convert SSA
	equation.convert(prop_conv);

	// the 'extra constraints'
	forall_expr_list(it, bmc_constraints)
		prop_conv.set_to_true(*it);
}

/*******************************************************************\

Function: bmct::run_decision_procedure

  Inputs:

 Outputs:

 Purpose:

\*******************************************************************/

decision_proceduret::resultt
bmct::run_decision_procedure(prop_convt &prop_conv)
{
	//  status() << "Passing problem to "
	//           << prop_conv.decision_procedure_text() << eom;

	prop_conv.set_message_handler(get_message_handler());

	// stop the time
	absolute_timet sat_start = current_time();

	do_conversion(prop_conv);

	//  status() << "Running " << prop_conv.decision_procedure_text() << eom;

	decision_proceduret::resultt dec_result = prop_conv.dec_solve();
	// output runtime

	absolute_timet sat_stop = current_time();
	//  status() << "Runtime decision procedure: "
	//             << (sat_stop-sat_start) << "s" << eom;

	return dec_result;
}

/*******************************************************************\

Function: bmct::run_decision_procedure

  Inputs:

 Outputs:

 Purpose:

\*******************************************************************/
decision_proceduret::resultt
bmct::incremental_solve(prop_convt &prop_conv, exprt &constraint)
{
	// stop the time
	absolute_timet sat_start = current_time();

	prop_conv.set_to_true(constraint);

	//  status() << "Running " << prop_conv.decision_procedure_text() << eom;

	decision_proceduret::resultt dec_result = prop_conv.dec_solve();
	// output runtime

	absolute_timet sat_stop = current_time();
	status() << "Runtime decision procedure: "
			 << (sat_stop - sat_start) << "s" << eom;

	return dec_result;
}

/*******************************************************************\

Function: bmct::report_success

  Inputs:

 Outputs:

 Purpose:

\*******************************************************************/

void bmct::report_success()
{
	result() << "VERIFICATION SUCCESSFUL" << eom;

	// write_true_witness();

	switch (ui)
	{
	case ui_message_handlert::PLAIN:
		break;

	case ui_message_handlert::XML_UI:
	{
		xmlt xml("cprover-status");
		xml.data = "SUCCESS";
		std::cout << xml;
		std::cout << "\n";
	}
	break;

	default:
		assert(false);
	}
}

/*******************************************************************\

Function: bmct::report_failure

  Inputs:

 Outputs:

 Purpose:

\*******************************************************************/

void bmct::report_failure()
{
	result() << "VERIFICATION FAILED" << eom;

	switch (ui)
	{
	case ui_message_handlert::PLAIN:
		break;

	case ui_message_handlert::XML_UI:
	{
		xmlt xml("cprover-status");
		xml.data = "FAILURE";
		std::cout << xml;
		std::cout << "\n";
	}
	break;

	default:
		assert(false);
	}
}

/*******************************************************************\

Function: bmct::show_program

  Inputs:

 Outputs:

 Purpose:

\*******************************************************************/

void bmct::show_program()
{
	unsigned count = 1;

	languagest languages(ns, new_ansi_c_language());

	std::cout << "\n"
			  << "Program constraints:" << "\n";

	for (symex_target_equationt::SSA_stepst::const_iterator
			 it = equation.SSA_steps.begin();
		 it != equation.SSA_steps.end(); it++)
	{
		if (it->is_assignment())
		{
			std::string string_value;
			languages.from_expr(it->cond_expr, string_value);
			std::cout << "(" << count << ") " << string_value << "\n";

			if (!it->guard.is_true())
			{
				languages.from_expr(it->guard, string_value);
				std::cout << std::string(i2string(count).size() + 3, ' ');
				std::cout << "guard: " << string_value << "\n";
			}

			count++;
		}
		else if (it->is_assert())
		{
			std::string string_value;
			languages.from_expr(it->cond_expr, string_value);
			std::cout << "(" << count << ") ASSERT("
					  << string_value << ") " << "\n";

			if (!it->guard.is_true())
			{
				languages.from_expr(it->guard, string_value);
				std::cout << std::string(i2string(count).size() + 3, ' ');
				std::cout << "guard: " << string_value << "\n";
			}

			count++;
		}
	}
}

/*******************************************************************\

Function: bmct::decide

  Inputs:

 Outputs:

 Purpose:

\*******************************************************************/

bool bmct::decide(prop_convt &prop_conv)
{
	if (options.get_bool_option("beautify-pbs") ||
		options.get_bool_option("beautify-greedy"))
		throw "sorry, this solver does not support beautification";

	prop_conv.set_message_handler(get_message_handler());

	bool result = true;

	switch (run_decision_procedure(prop_conv))
	{
	case decision_proceduret::D_UNSATISFIABLE:
		result = false;
		report_success();
		break;

	case decision_proceduret::D_SATISFIABLE:
		error_trace(prop_conv);
		report_failure();
		break;

	default:
		error() << "decision procedure failed" << eom;
	}

	return result;
}

/*******************************************************************\

Function: bmct::setup_unwind

  Inputs:

 Outputs:

 Purpose:

\*******************************************************************/

void bmct::setup_unwind()
{
	const std::string &set = options.get_option("unwindset");
	std::string::size_type length = set.length();

	for (std::string::size_type idx = 0; idx < length; idx++)
	{
		std::string::size_type next = set.find(",", idx);
		std::string val = set.substr(idx, next - idx);

		unsigned thread_nr;
		bool thread_nr_set = false;

		if (!val.empty() &&
			isdigit(val[0]) &&
			val.find(":") != std::string::npos)
		{
			std::string nr = val.substr(0, val.find(":"));
			thread_nr = unsafe_string2unsigned(nr);
			thread_nr_set = true;
			val.erase(0, nr.size() + 1);
		}

		if (val.rfind(":") != std::string::npos)
		{
			std::string id = val.substr(0, val.rfind(":"));
			long uw = unsafe_string2int(val.substr(val.rfind(":") + 1));

			if (thread_nr_set)
				symex.set_unwind_thread_loop_limit(thread_nr, id, uw);
			else
				symex.set_unwind_loop_limit(id, uw);
		}

		if (next == std::string::npos)
			break;
		idx = next;
	}

	if (options.get_option("unwind") != "")
		symex.set_unwind_limit(options.get_unsigned_int_option("unwind"));
}

// ==============================================================
// THE FOLLOWING FUNCTIONS ARE FOR YOGAR-CBMC
// ==============================================================
std::list<event_info> bmct::get_info_list()
{
	return race_reports;
}

static std::string race_identifier(const irep_idt &identifier)
{
	std::string result=id2string(identifier);
	if(result.compare(0, 3, "c::")==0)
		result.erase(0, 3);
	return result;
}

void bmct::detect_pthread_races()
{
	std::vector<pthread_race_reportt> reports;
	pthread_concurrency_semanticst semantics(equation, ns);
	dynamic_access_modet dynamic_access_mode=DYNAMIC_ACCESS_OFF;
	const std::string configured_mode=options.get_option("dynamic-accesses");
	if(configured_mode=="exact")
		dynamic_access_mode=DYNAMIC_ACCESS_EXACT;
	else if(configured_mode=="symbolic")
		dynamic_access_mode=DYNAMIC_ACCESS_SYMBOLIC;
	pthread_race_detectort detector(
		equation, ns, get_message_handler(), semantics, dynamic_access_mode);
	detector.detect(reports);

	for(std::vector<pthread_race_reportt>::const_iterator
			it=reports.begin();
			it!=reports.end();
			++it)
	{
		const eventt &first=*it->first.event;
		const eventt &second=*it->second.event;
		int first_line=
			safe_string2int(id2string(first.source.pc->source_location.get_line()));
		int second_line=
			safe_string2int(id2string(second.source.pc->source_location.get_line()));
		if(first_line<=0)
			first_line=first.rline;
		if(second_line<=0)
			second_line=second.rline;

		std::string first_file=
			id2string(first.source.pc->source_location.get_file());
		std::string second_file=
			id2string(second.source.pc->source_location.get_file());
		const std::string original_file=options.get_option("original_file");
		if(first_file.empty())
			first_file=original_file;
		if(second_file.empty())
			second_file=original_file;

		event_info report(
			first_line,
			second_line,
			race_identifier(first.get_address()),
			first.is_shared_write() ? "write" : "read",
			second.is_shared_write() ? "write" : "read",
			race_identifier(first.source.pc->function),
			race_identifier(second.source.pc->function),
			first_file,
			second_file);
		report.src_thread=static_cast<int>(first.source.thread_nr);
		report.inter_thread=static_cast<int>(second.source.thread_nr);
		race_reports.push_back(report);
	}
}

bool bmct::run(goto_functionst &goto_functions, bool detect)
{

	tpbegin = clock();

	gf_ptr = &goto_functions;

	memory_model.reset(new memory_model_sct(ns));

	symex.set_message_handler(get_message_handler());
	symex.options = options;

	symex.last_source_location.make_nil();

	try
	{
		// goto_functions.output(ns, std::cout);

		// preprocess, if pointer pt is global, and pt = &data, then set data to be global
		equation.set_mutex_flag(goto_functions.mutex_flag);

		value_sett value_set;
		//    set_unwind_limit(goto_functions, value_set);
		setup_unwind();

		symex(goto_functions, value_set);

		equation.slice();

		if (detect)
		{
			race_reports.clear();
			std::cout << "Starting pthread MHP/HB data-race analysis...\n";
			if(equation.has_threads())
			{
				for(symex_target_equationt::SSA_stepst::iterator
						event=equation.SSA_steps.begin();
						event!=equation.SSA_steps.end();
						++event)
				{
					if(event->is_shared_read() || event->is_shared_write())
						event->rely=true;
				}

				// Reuse CBMC's shared-read/read-from constraints so path guards
				// from different threads are checked in one consistent
				// execution, rather than as unrelated SSA valuations.
				equation.set_order_flag(true);
				memory_model->set_message_handler(get_message_handler());
				(*memory_model)(equation);
			}
			if(options.get_bool_option("observe-dynamic-accesses"))
				observe_dynamic_accesses(equation, ns, std::cout);
			detect_pthread_races();
			// In detection mode false means the analysis completed normally.
			// Exceptions below return true and must be propagated by the CLI;
			// otherwise an empty report is indistinguishable from a proof of
			// race freedom.
			return false;
		}
		/*
			status() << "Starting Bounded Model Checking" << eom;

			std::vector<int> valid_threads;
			bool can_be_reduced = identify_same_threads(goto_functions, valid_threads);
		//    can_be_reduced = false;
			if (can_be_reduced && !has_pthread_join())
			{
				reduce_threads = true;
				SSA_steps = equation.SSA_steps;
				reduce_threads_num(memory_model, valid_threads);
			}
			else
			{
				if(equation.has_threads())
				{
				  memory_model->set_message_handler(get_message_handler());
				  (*memory_model)(equation);
				}
			}

			equation.set_guard_symbol();
			equation.record_id_symbol();

		//    if (equation.exceed_events_limit())
		//    	reduce_loop_bound(goto_functions, memory_model);
		// haining : Ignore warning
		//    statistics() << "size of program expression: "
		//                 << equation.SSA_steps.size()
		//                 << " steps" << eom;

		//    equation.output(std::cout);

			if (equation.exceed_events_limit()) {
				status() << "The event number (" << equation.events_num << ") exceeds the maximum_events_limit (1000)" << eom;
				status() << "The result is UNKNOW" << eom;
				return true;
		  }*/
	return true;
}

	catch (std::string &error_str)
	{
		message_streamt message_stream(get_message_handler());
		message_stream.err_location(symex.last_source_location);
		message_stream.error(error_str);
		return true;
	}

	catch (const char *error_str)
	{
		message_streamt message_stream(get_message_handler());
		message_stream.err_location(symex.last_source_location);
		message_stream.error(error_str);
		return true;
	}

	catch (std::bad_alloc)
	{
		error() << "Out of memory" << eom;
		return true;
	}
	/*
	  try
	  {
		if(options.get_option("slice-by-trace")!="")
		{
		  symex_slice_by_tracet symex_slice_by_trace(ns);

		  symex_slice_by_trace.slice_by_trace
		(options.get_option("slice-by-trace"), equation);
		}
	// haining : Ignore warning
	//    if(equation.has_threads())
	//    {
	//      // we should build a thread-aware SSA slicer
	//      statistics() << "no slicing due to threads" << eom;
	//    }
	//    else
	//    {
	//      if(options.get_bool_option("slice-formula"))
	//      {
	//        slice(equation);
	//        statistics() << "slicing removed "
	//                     << equation.count_ignored_SSA_steps()
	//                     << " assignments" << eom;
	//      }
	//      else
	//      {
	//        simple_slice(equation);
	//        statistics() << "simple slicing removed "
	//                     << equation.count_ignored_SSA_steps()
	//                     << " assignments" << eom;
	//      }
	//    }
	//
	//    {
	//      statistics() << "Generated " << symex.total_claims
	//                   << " VCC(s), " << symex.remaining_claims
	//                   << " remaining after simplification" << eom;
	//    }

		if(options.get_bool_option("show-vcc"))
		{
		  show_vcc();
		  return false;
		}

		if(options.get_bool_option("cover-assertions"))
		{
		  satcheckt satcheck;
		  satcheck.set_message_handler(get_message_handler());
		  bv_cbmct bv_cbmc(ns, satcheck);
		  bv_cbmc.set_message_handler(get_message_handler());

		  if(options.get_option("arrays-uf")=="never")
			bv_cbmc.unbounded_array=bv_cbmct::U_NONE;
		  else if(options.get_option("arrays-uf")=="always")
			bv_cbmc.unbounded_array=bv_cbmct::U_ALL;

		  cover_assertions(goto_functions, bv_cbmc);
		  return false;
		}

		// any properties to check at all?
		if(!options.get_bool_option("program-only") &&
		   symex.remaining_claims==0)
		{
		  report_success();

		  if (options.get_bool_option("parallel"))
		  {
			  attach_shared_memory();

			  // enter critical section
			  if(!semaphore_p(sem_id))
				  exit(EXIT_FAILURE);

			  if (refinement_buf[0] == '0')
			  {
				  process_num = process_id_buf[1];
	//    		  std::ofstream out(get_result_file_name().c_str(), std::ios::app);
	//    		  double total_time = (double)(clock() - tpbegin) / CLOCKS_PER_SEC;
	//    		  out << "True " << 0 << " " << 0 << " " << 0 << " " << 0 << " " << total_time << "\n";
	//    		  out.close();
			  }

			  // send the finish notice
			  refinement_buf[0] += 1;

			  // leave critical section
			  if(!semaphore_v(sem_id))
				exit(EXIT_FAILURE);

			  detach_shared_memory();

		  }

		  return false;
		}

		if(options.get_bool_option("all-properties"))
		{
		  satcheckt satcheck;
		  satcheck.set_message_handler(get_message_handler());
		  bv_cbmct bv_cbmc(ns, satcheck);
		  bv_cbmc.set_message_handler(get_message_handler());

		  if(options.get_option("arrays-uf")=="never")
			bv_cbmc.unbounded_array=bv_cbmct::U_NONE;
		  else if(options.get_option("arrays-uf")=="always")
			bv_cbmc.unbounded_array=bv_cbmct::U_ALL;

		  return all_properties(goto_functions, bv_cbmc);
		}

		if(options.get_bool_option("smt1"))
		  return decide_smt1();
		else if(options.get_bool_option("smt2"))
		  return decide_smt2();
		else if(options.get_bool_option("dimacs"))
		  return write_dimacs();
		else if(options.get_bool_option("refine"))
		  return decide_bv_refinement();
		else if(options.get_bool_option("aig"))
		  return decide_aig();
		else
		{
		  if(options.get_bool_option("program-only"))
		  {
			show_program();
			return false;
		  }

		  //================================
		  std::cout << "\n ^^^^^^^^^^^^^^^^^^^\n";
		  int result = reduce_threads ? decide_default(true) : decide_default(false);

		  // exceed the time limit, reduce the threads number
		  if (reduce_threads && result != 1) {
			  std::cout << "\n============================================\n";
			  std::cout << "Consider all threads\n";
			  std::cout << "============================================\n";
			  equation.SSA_steps.clear();
			  equation.choice_symbol_map.clear();
			  equation.SSA_steps = SSA_steps;
			  equation.order_flag = false;

			  if(equation.has_threads())
			  {
				memory_model->set_message_handler(get_message_handler());
				(*memory_model)(equation);
			  }

			  equation.set_guard_symbol();
			  equation.record_id_symbol();

			  result = decide_default();
		  }

		  return result;
		  //================================
		}
	  }

	  catch(std::string &error_str)
	  {
		error(error_str);
		return true;
	  }

	  catch(const char *error_str)
	  {
		error(error_str);
		return true;
	  }

	  catch(std::bad_alloc)
	  {
		error() << "Out of memory" << eom;
		return true;
	  }*/
}

//---------------------------------------------------------------
// Functions for dynamically set the loop bound
//---------------------------------------------------------------
void bmct::set_unwind_limit(const goto_functionst &goto_functions, value_sett &value_set)
{

	// preprocess, if pointer pt is global, and pt = &data, then set data to be global
	value_sett tmp;
	symex_target_equationt equation_pre(ns);
	symex_bmct symex_pre(ns, new_symbol_table, equation_pre);
	symex_pre.set_unwind_limit(1);
	// following, can get guard symbol, haining 19.09
	value_set = symex_pre(goto_functions, tmp);
	// get unwinding info
	setup_unwind();

	//	std::cout << symex_pre.has_array << " " << goto_functions.for_unwind_limit << "\n";
	// the program has arrays, set the unwind depth to be 2
	int max_limit = 2;
	int for_limit = goto_functions.for_unwind_limit;
	if (symex_pre.has_array && (for_limit > 0 && for_limit <= 10))
		max_limit = for_limit + 1;
	else if (symex_pre.has_array)
		max_limit = 2;
	else if (for_limit > 0)
	{
		max_limit = for_limit + 1;
	}

	//	std::ofstream out("cega.result", std::ios::app);
	//	out << max_limit << "\n";
	//	out.close();
	max_limit = 1;
	if (options.get_option("unwind") != "")
		max_limit = options.get_unsigned_int_option("unwind");

	//	std::cout << "--unwind " << max_limit << "\n";
	symex.set_unwind_limit(max_limit);
}

// ------------------------------------------------------------
// Functions for reduce threads number
// ------------------------------------------------------------
void bmct::reduce_threads_num(std::auto_ptr<memory_model_baset> &memory_model, std::vector<int> &valid_threads)
{
	std::cout << "reduce the number of those same threads to a half\n";

	std::list<symex_target_equationt::SSA_stept> SSA_steps;
	bool create_invalid_thread = false;
	for (eventst::const_iterator e_it = equation.SSA_steps.begin();
		 e_it != equation.SSA_steps.end(); e_it++)
	{
		if (!e_it->is_constraint() && valid_threads[e_it->source.thread_nr] == 1)
			SSA_steps.push_back(*e_it);
	}

	equation.SSA_steps.clear();
	equation.choice_symbol_map.clear();
	equation.SSA_steps = SSA_steps;
	equation.order_flag = true;

	// add a partial ordering, if required
	if (equation.has_threads())
	{
		memory_model->set_message_handler(get_message_handler());
		(*memory_model)(equation);
	}
}

bool bmct::identify_same_threads(goto_functionst &goto_functions, std::vector<int> &valid_threads)
{
	bool can_be_reduced = false;
	std::vector<std::vector<int>> same_threads;
	int assignments_num[1000] = {0};
	unsigned max = 0;
	for (eventst::const_iterator e_it = equation.SSA_steps.begin();
		 e_it != equation.SSA_steps.end(); e_it++)
	{
		if (e_it->is_assignment())
		{
			assignments_num[e_it->source.thread_nr]++;
			if (e_it->source.thread_nr >= max)
				max = e_it->source.thread_nr;
		}
	}

	size_t i, j;
	for (i = 1; i <= max; i++)
	{
		for (j = 0; j < same_threads.size(); j++)
		{
			if (is_same_thread(goto_functions, i, same_threads[j][0]))
			{
				same_threads[j].push_back(i);
				break;
			}
		}
		if (j == same_threads.size())
		{
			std::vector<int> tmp;
			tmp.push_back(i);
			same_threads.push_back(tmp);
		}
	}

	equation.same_threads_id[0] = -1;
	for (i = 0; i < same_threads.size(); i++)
	{
		for (j = 0; j < same_threads[i].size(); j++)
			equation.same_threads_id[same_threads[i][j]] = i;
	}

	valid_threads.push_back(1);
	for (i = 1; i <= max; i++)
		valid_threads.push_back(0);
	for (i = 0; i < same_threads.size(); i++)
	{
		if (same_threads[i].size() > 1)
		{
			for (j = 0; j < same_threads[i].size() / 2; j++)
				valid_threads[same_threads[i][j]] = 1;
			can_be_reduced = true;
		}
		else
		{
			valid_threads[same_threads[i][0]] = 1;
		}
	}

	//	for (i = 0; i < valid_threads.size(); i++)
	//		std::cout << valid_threads[i] << " ";
	//	std::cout << "\n";

	return can_be_reduced;
}

bool bmct::is_same_thread(goto_functionst &goto_functions, int id1, int id2)
{
	irep_idt func_name1 = equation.thread_function_map[id1];
	irep_idt func_name2 = equation.thread_function_map[id2];
	if (func_name1 == func_name2)
		return true;

	return goto_functions.is_same_func(ns, func_name1, func_name2);
}

bool bmct::has_pthread_join()
{
	for (eventst::const_iterator e_it = equation.SSA_steps.begin();
		 e_it != equation.SSA_steps.end(); e_it++)
	{
		if (e_it->is_thread_join())
			return true;
	}
	return false;
}

// ------------------------------------------------------------
// Functions for reduce loop bound
// ------------------------------------------------------------
void bmct::reduce_loop_bound(const goto_functionst &goto_functions,
							 std::auto_ptr<memory_model_baset> &memory_model)
{
	std::cout << "reduce unwind of unbounded loops\n";

	//	equation.symmetry_flag = true;

	//	equation.set_order_flag(true);

	compute_reduced_unwind();

	setup_unwind();

	equation.clear();

	symex(goto_functions);

	equation.slice();

	if (equation.has_threads())
	{
		memory_model->set_message_handler(get_message_handler());
		(*memory_model)(equation);
	}
}

void bmct::compute_reduced_unwind()
{
	std::string unwindset_value;
	size_t i;
	for (i = 0; i < symex.unbounded_loops.size() - 1; i++)
	{
		unwindset_value += as_string(symex.unbounded_loops[i]) + std::string(":1,");
	}
	unwindset_value += as_string(symex.unbounded_loops[i]) + std::string(":1");
	options.set_option("unwindset", unwindset_value.c_str());

	std::cout << "set --unwindset " << unwindset_value << "\n";
}

// ------------------------------------------------------------------
// Functions for writting witness.graphml
// ------------------------------------------------------------------
void bmct::write_true_witness()
{
	std::ofstream out("witness.graphml", std::ios::out);
	write_graphml_true(out, options.get_option("original_file"));
	out.close();
}
#include <unistd.h>
#include <sys/stat.h>
std::string generate_graphml_file_name(const std::string &full_name)
{
	int pos = full_name.size() - 1;
	while (pos >= 0 && full_name[pos] != '\\')
		pos--;
	pos++;
	std::string file_name = full_name.substr(pos, full_name.size() - pos);
	std::string new_file_name = "graphml-tmp\\" + file_name.substr(0, file_name.size() - 1) + "graphml";
	if (access("graphml-tmp\\", 0) == -1)
	{
		if (!mkdir("graphml-tmp\\", 0777))
		{
			std::cout << "Error in create yogar-tmp directory.\n";
		}
	}
	return new_file_name;
}

void bmct::write_false_witness(const prop_convt &prop_conv, std::vector<irep_idt> &write_order)
{
	goto_tracet goto_trace;
	build_goto_trace_eog(equation, prop_conv, ns, goto_trace, write_order);
	//	build_goto_trace(equation, prop_conv, ns, goto_trace);
	goto_trace.output(ns, std::cout);
	graphmlt cex_graph;
	convert(ns, goto_trace, cex_graph);

	//	std::string name = generate_graphml_file_name(options.get_option("original_file"));
	//	std::ofstream out(name.c_str(), std::ios::out);
	std::ofstream out("witness.graphml", std::ios::out);
	write_graphml_false(cex_graph, out, options.get_option("original_file"));
	out.close();
}

void bmct::report_success_witness()
{
	result() << "VERIFICATION SUCCESSFUL" << eom;

	// write_true_witness();

	switch (ui)
	{
	case ui_message_handlert::PLAIN:
		break;

	case ui_message_handlert::XML_UI:
	{
		xmlt xml("cprover-status");
		xml.data = "SUCCESS";
		std::cout << xml;
		std::cout << "\n";
	}
	break;

	default:
		assert(false);
	}
}

void bmct::report_failure_witness(const prop_convt &prop_conv, std::vector<irep_idt> &write_order)
{
	result() << "VERIFICATION FAILED\n"
			 << eom;

	status() << "Building error trace\n"
			 << eom;

	write_false_witness(prop_conv, write_order);

	switch (ui)
	{
	case ui_message_handlert::PLAIN:
		break;

	case ui_message_handlert::XML_UI:
	{
		xmlt xml("cprover-status");
		xml.data = "FAILURE";
		std::cout << xml;
		std::cout << "\n";
	}
	break;

	default:
		assert(false);
	}
}
