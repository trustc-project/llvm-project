package javamop.parser.ast.aspectj;

import javamop.parser.ast.Node;
import javamop.parser.ast.visitor.GenericVisitor;
import javamop.parser.ast.visitor.PointcutVisitor;
import javamop.parser.ast.visitor.VoidVisitor;

public class UDPointCut extends PointCut{
    private final String UDPattern;

    public UDPointCut(int line, int column, String type, String target){
        super(line, column, type);
        this.UDPattern = target;
    }

    @Override
    public String toString() {
        //return "ud(" + this.UDPattern + ")";
        return "ud(" + this.UDPattern ;
    }

    public String getTarget() { return UDPattern; }

    @Override
    public <A> void accept(VoidVisitor<A> v, A arg) {
        v.visit(this, arg);
    }

    @Override
    public <R, A> R accept(GenericVisitor<R, A> v, A arg) {
        return v.visit(this, arg);
    }

    @Override
    public <R, A> R accept(PointcutVisitor<R, A> v, A arg) {
        return v.visit(this, arg);
    }
}
