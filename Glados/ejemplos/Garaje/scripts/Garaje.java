import glados.*;

// @props {"destino":"llave","puerta":"porton","espera":0.2,"altura":3.5}
public class Garaje extends Script {
    public void onReady() {
        listen("aceptar", data -> {
            game.quest("garaje", "activa");
            reference("destino").visible(true);
            self.visible(false);
            after(number("espera", .2), () -> game.message("BUSCAR"));
        });
        listen("abrir", data -> {
            if (game.count("llave") > 0) game.timeline("Entrada");
        });
        listen("finGaraje", data -> {
            if (persistent.put("abierto", true) != null) return;
            Entity puerta = reference("puerta");
            puerta.move(puerta.x(), number("altura", 3.5), puerta.z());
            puerta.collider(false);
            game.quest("garaje","completada");
            game.message("LISTO");
            game.save();
            log("Misión completada");
        });
    }
}
