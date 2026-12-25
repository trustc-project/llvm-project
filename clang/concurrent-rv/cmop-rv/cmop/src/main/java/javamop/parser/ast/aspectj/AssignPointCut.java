package javamop.parser.ast.aspectj;

import javamop.parser.ast.Node;
import javamop.parser.ast.visitor.GenericVisitor;
import javamop.parser.ast.visitor.PointcutVisitor;
import javamop.parser.ast.visitor.VoidVisitor;

public class AssignPointCut extends PointCut{
    private final TypePattern assignPattern;

    public AssignPointCut(int line, int column, String type, TypePattern target){
        super(line, column, type);
        this.assignPattern = target;
    }

    public TypePattern getTarget() { return assignPattern; }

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
