package javamop.parser.ast;

import javamop.parser.ast.aspectj.BaseTypePattern;
import javamop.parser.ast.visitor.GenericVisitor;
import javamop.parser.ast.visitor.VoidVisitor;

public final class UsingDeclaration extends Node {

    private final BaseTypePattern type;

    public UsingDeclaration(int line, int column, BaseTypePattern type) {
        super(line, column);
        this.type=type;
    }


    public BaseTypePattern getType() {
        return type;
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