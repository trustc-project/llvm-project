/* Copyright (c) 2012-2017 The ANTLR Project. All rights reserved.
 * Use of this file is governed by the BSD 3-clause license that
 * can be found in the LICENSE.txt file in the project root.
 */
//
//
//  Created by Mike Lischke on 13.03.16.
//

#include "antlr.h"
#include "antlr4-runtime.h"
#include "aspectLexer.h"
#include "aspectParser.h"
#include "aspectVistor.h"
#include <unistd.h>
using namespace antlrcpptest;
using namespace antlr4;
///
///load lexer info from file and parse
///
/// return variable "env"

Env getInfoFromPath(string fileName) {
   // fileName="/home/yjq/fuzzMOP/examples/CFG/Stack/stackfaspect/stackfMonitorAspect.ah";
    std::ifstream stream(fileName);
    assert(stream.good() && " open aspect ah file failed");
    ANTLRInputStream input(stream);
    aspectLexer lexer(&input);
    CommonTokenStream tokens(&lexer);
    tokens.fill();
//    for (auto token : tokens.getTokens()) {
//        std::cout << token->toString() << std::endl;
//    }
    aspectParser parser(&tokens);
    //tree::ParseTree* tree = parser.start();
    //std::cout << tree->toStringTree(&parser) << std::endl ;
    aspectVisitor visitor;
    aspectParser::StartContext *context=parser.start();
    auto env=visitor.visitStart(context,fileName).as<Env>();
    return env;
}
