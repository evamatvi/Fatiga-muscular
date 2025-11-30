import java.util.ArrayList;
import java.util.Iterator;
import java.util.Scanner;

public class Dialeg {
    private Simulacio simulacio;
    private Scanner scanner;

    /**
     * @ pre - -
     * @ post Crea una instància de Dialeg amb un Scanner actiu per llegir dades de l'usuari
     */
    public Dialeg() {
        scanner = new Scanner(System.in);
    }

    /**
     * @ pre El paràmetre missatge no és null
     * @ post Mostra el missatge i retorna un valor double vàlid introduït per l’usuari
     */
    private double entraDouble(String missatge) {
        System.out.print(missatge);
        while (!scanner.hasNextDouble()) {
            System.out.print("Valor invàlid. Torna-ho a intentar: ");
            scanner.next();
        }
        double valor = scanner.nextDouble();
        scanner.nextLine();
        return valor;
    }


    /**
     * @ pre El paràmetre missatge no és null
     * @ post Mostra el missatge i retorna una línia de text no nul·la (pot ser buida)
     */
    private String entraText(String missatge) {
        System.out.print(missatge);
        return scanner.nextLine().trim();
    }
    /**
     * @ pre El paràmetre missatge no és null
     * @ post Mostra el missatge i retorna el primer caràcter introduït (en majúscules); si està buit, retorna un espai
     */
    public char entraCaracter(String missatge) {
        System.out.print(missatge);
        String entrada = scanner.nextLine().trim().toUpperCase();
        return !entrada.isEmpty() ? entrada.charAt(0) : ' ';
    }
    /**
     * @ pre La simulació conté almenys una regió inicialitzada
     * @ post Mostra totes les regions disponibles i retorna el nom d’una regió seleccionada per l’usuari (null si no coincideix cap)
     */
    public String triaRegio() {
        System.out.println("Regions disponibles:");
        Iterator<String> it = simulacio.nomRegions();
        while (it.hasNext()) {
            String regio = it.next();
            System.out.println("- " + regio);
        }

        String entrada = entraText("Introdueix el nom de la regió: ");
        it = simulacio.nomRegions();
        while (it.hasNext()) {
            String regio = it.next();
            if (regio.equalsIgnoreCase(entrada)) {
                return regio;
            }
        }

        System.out.println("Regió no trobada.");
        return null;
    }


    /**
     * @ pre La simulació ha estat inicialitzada i conté regions amb virus actius o no
     * @ post Mostra la llista de virus actius d'una regió seleccionada per l'usuari, o un missatge si no n'hi ha
     */

    private void opcioDialegVirus() {
        String nomRegio = triaRegio();
        ArrayList<String> nomsVirus = simulacio.obtenirNomsVirusRegio(nomRegio);
        if (nomsVirus.isEmpty()) {
            System.out.println("No hi ha cap virus actiu a la regió.");
            return;
        }

        System.out.println("Virus detectats:");
        for (int i = 0; i < nomsVirus.size(); i++) {
            System.out.println((i + 1) + ") " + nomsVirus.get(i));
        }
    }

    /**
     * @ pre La simulació ha estat inicialitzada prèviament amb el mètode inicialitzarSimulacio
     * @ post Mostra el menú principal i permet a l’usuari executar accions sobre la simulació fins que decideix sortir
     */


    public void menuPrincipal() {
        boolean sortir = false;
        while (!sortir) {
            System.out.println("\n--- MENÚ PRINCIPAL ---");
            System.out.println("A) Triar regió i mostrar diàleg de virus");
            System.out.println("B) Aplicar o desfer confinaments");
            System.out.println("C) Avançar dia");
            System.out.println("S) Sortir");
            char opcio = entraCaracter("Escull una opció: ");

            switch (opcio) {
                case 'A':
                    opcioDialegVirus();
                    break;
                case 'B':
                    possibleConfinament();
                    break;
                case 'C':
                    String nomRegio = entraText("Nom de la regió: ");
                    String nomVirus = entraText("Nom del virus: ");
                    simulacio.avancarDia(nomRegio, nomVirus);                    break;
                case 'S':
                    sortir = true;
                    break;
                default:
                    System.out.println("Opció no vàlida.");
            }
        }
    }

    /**
     * @ pre La simulació ha estat inicialitzada i conté regions vàlides
     * @ post Permet aplicar o desfer confinaments durs o tous sobre una regió, segons l’entrada de l’usuari
     */
    public void possibleConfinament() {
        char resposta = entraCaracter("VOLS MODIFICAR CONFINAMENTS? (S/N): ");
        if (resposta == 'S') {
            String nom = entraText("Nom de la regió: ");
            Regio regio = simulacio.coneixerRegio(nom);
            if (regio == null) {
                System.out.println("Regió no trobada.");
                return;
            }

            char accio = entraCaracter("APLICAR (A) o DESFER (D) el confinament?: ");
            char tipus = entraCaracter("TIPUS DE CONFINAMENT: DUR (D) o TOU (T)?: ");

            if (accio == 'A') {
                if (tipus == 'D') {
                    double novaRatio = entraDouble("Nova ràtio interna de contactes: ");
                    simulacio.confinamentDur(nom, novaRatio);
                } else if (tipus == 'T') {
                    simulacio.confinamentTou(nom);
                }
            } else if (accio == 'D') {
                if (tipus == 'D') {
                    simulacio.desconfinamentDur(nom);
                } else if (tipus == 'T') {
                    simulacio.desconfinamentTou(nom);
                }
            }
        } else {
            System.out.println("No s'ha aplicat cap modificació de confinament.");
        }
    }
    /**
     * @ pre Simulacio no és null
     * @ post Assigna la instància de Simulacio que es farà servir dins del diàleg
     */
    public void inicialitzarSimulacio(Simulacio simulacio) {
        this.simulacio = simulacio;
    }
}
