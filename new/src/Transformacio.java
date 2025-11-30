import java.util.HashMap;
import java.util.Map;

public class Transformacio {
    // Mòdul funcional que transforma objectes DTO en objectes de l'aplicació
    public static Regio obtenirRegio(LlegirRegio.LecturaRegio rLec) {
        // Validació de les dades de la regió
        if (rLec == null || rLec.nom() == null || rLec.nom().trim().isEmpty()
                || rLec.habitants() <= 0 || rLec.mob_interna() <= 0) {
            throw new IllegalArgumentException("Dades de RegioLectura no vàlides");
        }

        // Mapa de veïnes si hi ha informació
        Map<String, Float> veines = new HashMap<>();
        if (rLec.veines() != null) {
            veines.putAll(rLec.veines());
        }

        // Crear un objecte Regio amb les dades de RegioLectura
        return new Regio(rLec.nom(), rLec.habitants(), rLec.mob_interna(), veines);
    }
}
