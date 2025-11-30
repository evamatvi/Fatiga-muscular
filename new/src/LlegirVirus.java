/**
 * @ class LlegirVirus
 *
 * @ brief  Llegir les dades del virus a partir del fitxer
 *
 * @ author Iman
 */

import java.io.File;
import java.io.FileNotFoundException;
import java.util.ArrayList;
import java.util.NoSuchElementException;
import java.util.Scanner;

public class LlegirVirus {

    static class LecturaVirus {
        String nom;
        String tipus;
        String familia;
        double prob_malaltia;
        double incubacio;
        double latencia;
        double durada_malaltia;
        double durada_contagi;
        double durada_immunitat;
        double mortalitat;
        double taxa_contagi;
        double prob_mutacio_copia;
        double prob_mutacio_coincidencia;

    }

    /**
     * Pre: El fitxer existeix, està en format de text correcte (amb seccions "families"
     * i "virus", separades per línies amb '*').
     *
     * Post: Retorna una llista amb tots els objectes Virus llegits del fitxer.
     * Cada virus està correctament associat a la seva família, i aquestes famílies es creen i
     * s'emmagatzemen durant el procés. Si hi ha errors de format o lectura, es llança una excepció IOException.
     */
    public static ArrayList<LecturaVirus> llegir(ArrayList<LecturaVirus> llistaVirus) {
        try {
            Scanner s;
            s = new Scanner(new File("virus.txt"));
            String item = s.next();
            if (item.equals("virus")){
                LecturaVirus virus = new LecturaVirus();
                while (s.hasNext()) {
                    item = s.nextLine();
                    String[] elementos = item.split(" ");
                    item = elementos[0];
                    if (item.equals("nom")){
                        virus.nom = elementos[1];
                    }
                    else if(item.equals("tipus")){
                        virus.tipus = elementos[1];
                    }
                    else if (item.equals("familia")){
                        virus.familia = elementos[1];
                    }
                    else if(item.equals("prob_malaltia")){
                        virus.prob_malaltia = Double.parseDouble(elementos[1]);
                    }
                    else if(item.equals("incubacio")){
                        virus.incubacio = Double.parseDouble(elementos[1]);
                    }
                    else if(item.equals("latencia")){
                        virus.latencia = Double.parseDouble(elementos[1]);
                    }
                    else if (item.equals("durada_malaltia")){
                        virus.durada_malaltia = Double.parseDouble(elementos[1]);
                    }
                    else if(item.equals("durada_contagi")){
                        virus.durada_contagi= Double.parseDouble(elementos[1]);
                    }
                    else if(item.equals("durada_immunitat")){
                        virus.durada_immunitat= Double.parseDouble(elementos[1]);
                    }
                    else if(item.equals("mortalitat")){
                        virus.mortalitat = Double.parseDouble(elementos[1]);
                    }
                    else if(item.equals("taxa_contagi")){
                        virus.taxa_contagi = Double.parseDouble(elementos[1]);
                    }
                    else if(item.equals("prob_mutacio_copia")){
                        virus.prob_mutacio_copia = Double.parseDouble(elementos[1]);
                    }
                    else if (item.equals("prob_mutacio_coincidencia")){
                        virus.prob_mutacio_coincidencia = Double.parseDouble(elementos[1]);
                    }
                    else if (item.equals("*")){
                        llistaVirus.add(virus);
                        virus = new LecturaVirus();
                    }
                }
            }
        }
        catch (FileNotFoundException e) {
            System.err.println("L'arxiu no existeix");
            System.exit(1);
        }
        catch (NoSuchElementException e) {
            System.err.println("L'arxiu está buit");
            System.exit(1);
        }

        return llistaVirus;
    }
}

