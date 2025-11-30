
import java.util.ArrayList;
import java.util.List;
public class Familia{

//Atributs
private String nom;
private double pMut2E;
private double tpcMax;
private List<Virus> llistaVirus;

//Descripció general: Gestionar el nom de la família del virus

public Familia(String nomFamilia, double mut2E, double tpcMax) {
    this.nom = nomFamilia;
    this.pMut2E = mut2E;
    this.tpcMax = tpcMax;
    this.llistaVirus = new ArrayList<>();
}
// @ Pre: nomFamilia no pot ser nul.
// @ Post: Tenim el nom de la família del virus.
public String nom() {
    return nom;
}

// @ Pre: --
// @ Post: Retorna el valor que té
public double pMut2E() {
    return pMut2E;
}

// @ Pre: - -
// @ Post: Retorna el valor que té
public double tpcMax(){
    return tpcMax;
}

// @ Pre: Virus no pot ser nul.
// @ Post: Afegeix el virus a la llista, si virus és nul retorna error.
public void afegirVirus(Virus v) {
    if (v == null) {
        throw new IllegalArgumentException("El virus no pot ser nul.");
    }
    llistaVirus.add(v);
}

/// Mètode per mostrar informació de la família i els seus virus (mostra tot lo que família)
@Override
/// @ Pre:La llista virus i familia han d’estar inicialitzats.
/// @ Post: Retorna una cadena que mostra la familia i el virus associat a aquesta.
public String toString() {
    return "Familia{" +
            "nom=  "+ nom +
            ", pMut2E= " + pMut2E +
            ", tpcMax= " + tpcMax +
            '}';
}

}

