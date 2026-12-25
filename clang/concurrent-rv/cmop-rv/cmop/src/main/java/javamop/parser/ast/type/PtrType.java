package javamop.parser.ast.type;

import javamop.parser.ast.visitor.GenericVisitor;
import javamop.parser.ast.visitor.VoidVisitor;

public final class PtrType extends Type {

    private final Type type;

    private final int ptrCount;

    public PtrType(int line, int column, Type type, int ptrCount) {
        super(line, column);
        this.type = type;
        this.ptrCount = ptrCount;
    }

    public Type getType() {
        return type;
    }

    public int getPtrCount() {
        return ptrCount;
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
