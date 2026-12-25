package javamop.parser.ast;

import javamop.parser.ast.expr.NameExpr;
import javamop.parser.ast.visitor.GenericVisitor;
import javamop.parser.ast.visitor.VoidVisitor;

public final class IncludeDeclaration extends Node {

    private final NameExpr name;
    private final int type;//1=<> 2=""

    public IncludeDeclaration(int line, int column, NameExpr name,int type) {
        super(line, column);
        this.name = name;
        this.type=type;
    }

    public NameExpr getName() {
        return name;
    }
    public int getType() { return type;}

    @Override
    public <A> void accept(VoidVisitor<A> v, A arg) {
        v.visit(this, arg);
    }

    @Override
    public <R, A> R accept(GenericVisitor<R, A> v, A arg) {
        return v.visit(this, arg);
    }

}