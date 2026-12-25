package glados;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;

/** Framed, big-endian values. Only plain data crosses the process boundary. */
final class Wire {
    static final int LIMIT=64*1024*1024;
    static Object read(DataInputStream in) throws IOException {
        return switch(in.readUnsignedByte()) {
            case 0 -> null;
            case 1 -> in.readBoolean();
            case 2 -> in.readDouble();
            case 3 -> new String(in.readNBytes(in.readInt()),StandardCharsets.UTF_8);
            case 4 -> {
                var list=new ArrayList<>();
                for(int n=in.readInt();n>0;n--)list.add(read(in));
                yield list;
            }
            case 5 -> {
                var map=new LinkedHashMap<String,Object>();
                for(int n=in.readInt();n>0;n--)map.put((String)read(in),read(in));
                yield map;
            }
            default -> throw new IOException("Tipo desconocido");
        };
    }
    static void write(DataOutputStream out,Object v) throws IOException {
        switch(v){
            case null -> out.writeByte(0);
            case Boolean b -> {out.writeByte(1);out.writeBoolean(b);}
            case Number n -> {out.writeByte(2);out.writeDouble(n.doubleValue());}
            case List<?> l -> {
                out.writeByte(4);out.writeInt(l.size());
                for(var item:l)write(out,item);
            }
            case Map<?,?> m -> {
                out.writeByte(5);out.writeInt(m.size());
                for(var entry:m.entrySet()){
                    write(out,entry.getKey().toString());write(out,entry.getValue());
                }
            }
            default -> {
                byte[] data=v.toString().getBytes(StandardCharsets.UTF_8);
                out.writeByte(3);out.writeInt(data.length);out.write(data);
            }
        }
    }
    public static void main(String[] args) throws IOException {
        var in=new DataInputStream(new BufferedInputStream(System.in));
        var out=new DataOutputStream(new BufferedOutputStream(System.out));
        System.setOut(System.err);
        var game=new Game();
        while(true){
            int size;
            try{size=in.readInt();}catch(EOFException end){return;}
            if(size<1||size>LIMIT)throw new IOException("Tamaño inválido");
            var input=new DataInputStream(new ByteArrayInputStream(in.readNBytes(size)));
            String op=(String)read(input);
            var buffer=new ByteArrayOutputStream();
            try{
                write(new DataOutputStream(buffer),game.dispatch(op,Game.map(read(input))));
            }catch(Throwable failure){
                failure.printStackTrace();
                buffer.reset();
                write(new DataOutputStream(buffer),Map.of("error",failure.toString()));
            }
            out.writeInt(buffer.size());buffer.writeTo(out);out.flush();
            if(op.equals("stop"))return;
        }
    }
}
