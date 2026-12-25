//
// Created by sd on 2022/7/29.
//

#include "c/CodeRefactorASTConsumer.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/FrontendPluginRegistry.h"
#include "clang/Tooling/CommonOptionsParser.h"
#include "clang/Tooling/Tooling.h"
#include "clang/Tooling/Refactoring.h"
#include "clang/Basic/LangOptions.h"
#include "cxx/CXXCodeRefactorASTConsumer.h"
#include "clang/Lex/Preprocessor.h"
#include "clang/Lex/PPCallbacks.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;
using namespace clang;
using namespace ast_matchers;
const string Cprefix = ".c";
const string CXXPrefix = ".cpp";

/*class IncludePrinter : public PPCallbacks {
public:
    // 用于存储第一级头文件的路径
    std::set<std::string> FirstLevelIncludes;
    bool FirstInclude = true;

    // 当预处理器遇到 `#include` 时调用
    void InclusionDirective(SourceLocation HashLoc, const Token &IncludeTok,
                            StringRef FileName, bool IsAngled, CharSourceRange Range,
                            const FileEntry *File, StringRef SearchPath, StringRef RelativePath,
                            const clang::Module *Imported, SrcMgr::CharacteristicKind FileType) override  {
        // 如果这是第一级包含，记录路径
        if (FirstInclude && File) {
            FirstLevelIncludes.insert(File->getName().str());
        }

        // 标记后续的包含不再记录
        FirstInclude = false;
    }
};*/
//===----------------------------------------------------------------------===//
// PluginASTAction
//===----------------------------------------------------------------------===//
class CodeRefactorPluginAction : public PluginASTAction {
public:

    std::unique_ptr<ASTConsumer> CreateASTConsumer(CompilerInstance &CI,
                                                   StringRef file) override {
        std::string result;
            return std::make_unique<CXXCodeRefactorASTConsumer>(
                    aspectPath, file.str(), CI, printSource, syncModel, afl, result,isrtems,concurrentMode,monitorPrefix,deadlockMode,dataraceMode,ikosResultPath);
        }

    ActionType getActionType() { return AddBeforeMainAction; }

    bool ParseArgs(const CompilerInstance &CI,
                   const std::vector<std::string> &Args) override {

        for (StringRef Arg: Args) {
            if (Arg.startswith("-aspectpath=")) {
                aspectPath = Arg.substr(strlen("-aspectpath=")).str();
            } else if (Arg.startswith("-print"))
                printSource = true;
            else if (Arg.startswith("-rtems"))
                isrtems = true;
            else if (Arg.startswith("-help")) {
                PrintHelp(llvm::errs());
                compile = false;
                return false;
            } else if (Arg.startswith("-v")) {
                PrintVersion(llvm::errs());
                compile = false;
                return false;
            } else if (Arg.startswith("-sync")) {
                syncModel=true;
            }else if(Arg.startswith("-concurrent"))
            {
                concurrentMode=true;
            }else if(Arg.startswith("-deadlock"))
            {
                deadlockMode=true;
            }else if(Arg.startswith("-datarace"))
            {
                dataraceMode=true;
            }else if(Arg.startswith("-afl"))
            {
                afl=true;
            }else if(Arg.startswith("-monitorprefix=")) {
                monitorPrefix = Arg.substr(strlen("-monitorprefix=")).str();
            }else if(Arg.startswith("-ikos=")) {
                ikosResultPath = Arg.substr(strlen("-ikos=")).str();
            }
            else {
                llvm::errs() << "Unrecognized errors!" << "\n";
                PrintHelp(llvm::errs());
                return false;
            }

        }
        if (aspectPath.empty() && compile && !concurrentMode) {
            llvm::errs() << "ERROR:Please set the -aspectpath argument!" << "\n";
            PrintHelp(llvm::errs());
            return false;
        }
        if (!aspectPath.empty() && !checkAspectValid()) {
            llvm::outs() << aspectPath << "\n";
            llvm::outs() << "aspectPath is illegal,the suffix of input file must be .ah!" << "\n";
            return false;
        }

        return true;
    }

    void PrintHelp(llvm::raw_ostream &ros) {
        PrintVersion(ros);
        ros << "Necessary Arguments:" << "\n";
        ros << "  -aspectpath=<The path of .ah file.>" << "\n";
        ros << "Optional Arguments:" << "\n";
        ros << "  -print Print the instrumented source file." << "\n";
        ros << "  -sync Instrumention with synchorize model." << "\n";
        ros << "  -rtems Print the instrumented code file for rtems"<<"\n";
        ros << "Common Arguments:" << "\n";
        ros << "  -help Print the usage of Knic." << "\n";
        ros << "  -v Print the Version of Knic." << "\n";
    }

    void PrintVersion(llvm::raw_ostream &ros) {
        ros << "Help for ConcurrentRV goes here\n";
        ros << "ConcurrentRV V1.0." << "\n";
        ros << "Based on LLVM version 15.0.2" << "\n";
        ros << "DEBUG build with assertions." << "\n";
        ros << "Default target: x86_64-unknown-linux-gnu" << "\n";
        ros << "Host CPU: skylake" << "\n";
    }
    bool checkAspectValid() {
        std::string suffix = aspectPath.substr(aspectPath.find_last_of('.'));
        if (suffix == ".ah")
            return true;
        return false;
    }

private:
    //std::string aspectPath = "/home/yjq/fuzzMOP/examples/C/UAF/UAFaspect/UAFMonitorAspect.ah";
    std::string aspectPath = "";
    bool compile = true;
    bool printSource = false;   // default OFF: the _instrumentation.i dump recurses via StmtPrinter and overflows the stack on large functions; enable with -print
    bool syncModel=false;
    bool afl= false;
    bool isrtems = false;
    bool concurrentMode = false;
    bool deadlockMode = false;
    bool dataraceMode = false;
    std::string monitorPrefix;
    std::string ikosResultPath;
    //bool syncModel=true;
};
//===----------------------------------------------------------------------===
// Command line options
//===----------------------------------------------------------------------=

/*static cl::OptionCategory CodeRefactorCategory("aspectcc options");
static cl::opt<std::string> AspectPathOpt{
        "aspectpath", cl::desc("The path of the aspect file"),
        cl::Required, cl::init(""), cl::cat(CodeRefactorCategory)};*/

//===----------------------------------------------------------------------===
// check one file
//===----------------------------------------------------------------------===
/*int main(int Argc, const char **Argv) {
    llvm::cl::SetVersionPrinter([](llvm::raw_ostream &OS) {
        OS << "Aspectcc V1.0." << "\n";
        OS << "Based on LLVM version 15.0.2" << "\n";
        OS << "DEBUG build with assertions." << "\n";
        OS << "Default target: x86_64-unknown-linux-gnu" << "\n";
        OS << "Host CPU: skylake" << "\n";
    });
    Expected<tooling::CommonOptionsParser> eOptParser =
            clang::tooling::CommonOptionsParser::create(Argc, Argv,
                                                        CodeRefactorCategory, llvm::cl::ZeroOrMore);
    if (auto E = eOptParser.takeError()) {
        errs() << "Problem constructing CommonOptionsParser "
               << toString(std::move(E)) << '\n';
        return EXIT_FAILURE;
    }


    clang::tooling::RefactoringTool Tool(eOptParser->getCompilations(),
                                         eOptParser->getSourcePathList());

    return Tool.run(clang::tooling::newFrontendActionFactory<CodeRefactorPluginAction>().get());
}*/



//-----------------------------------------------------------------------------
// Registration
//-----------------------------------------------------------------------------
static FrontendPluginRegistry::Add <CodeRefactorPluginAction>
        X(/*Name=*/"ConcurrentRV", /*Description=*/"The plugin aspect framework for C/C++.");
