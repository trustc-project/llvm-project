package javamop.parser.ast.aspectj;

import javamop.parser.ast.aspectj.PointCut;
import javamop.parser.ast.aspectj.TypePattern;
import javamop.parser.ast.visitor.GenericVisitor;
import javamop.parser.ast.visitor.VoidVisitor;

import java.util.List;

public class AstposPointCut extends PointCut {

    //private final List<TypePattern> results;

    private final String astpos;

    public AstposPointCut(int line, int column, String type, String ast){
        super(line, column, type);
        //this.results = results;
        this.astpos = ast;
    }

    @Override
    public String toString() {
        //return "ud(" + this.UDPattern + ")";
        return "astpos(" + this.astpos +")";
    }

    //public List<TypePattern> getResults() { return results; }


    public String getAstpos() {
        return astpos;
    }

    @Override
    public <A> void accept(VoidVisitor<A> v, A arg) {
        v.visit(this, arg);
    }

    @Override
    public <R, A> R accept(GenericVisitor<R, A> v, A arg) {
        return v.visit(this, arg);
    }
}

