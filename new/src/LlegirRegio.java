/**
 * @ class LlegirRegio
 *
 * @ brief  Llegir les dades de la regió a partir del fitxer
 *
 * @ author Iman
 */


import java.io.File;
import java.io.FileNotFoundException;
import java.util.*;



public class LlegirRegio {

    static class LecturaRegio{
        String nom;
        int habitants;
        int mob_interna;
        Map<String, Float> veines= new HashMap<>();
    }

    public static ArrayList<LecturaRegio> llegir(ArrayList<LecturaRegio> llistaRegio) {
        try {
            Scanner s;
            s = new Scanner(new File("regions.txt"));
            String item = s.next();
            if (item.equals("regions")){
                LecturaRegio regio = new LecturaRegio();
                while (s.hasNext()) {
                    item = s.nextLine();
                    String[] elementos = item.split(" ");
                    item = elementos[0];
                    if (item.equals("nom")){
                        regio.nom = elementos[1];
                    }
                    else if(item.equals("habitants")){
                        regio.habitants = Integer.parseInt(elementos[1]);
                    }
                    else if(item.equals("mob_interna")){
                        regio.mob_interna = Integer.parseInt(elementos[1]);
                    }
                    else if (item.equals("*")){
                        llistaRegio.add(regio);
                        regio = new LecturaRegio();
                    }
                    else if (item.equals("limits_i_mobilitat")){
                        int i=0;
                        String nomVeina;
                        while (s.hasNext()) {
                            item = s.nextLine();
                            elementos = item.split(" ");
                            nomVeina = elementos[0];
                            if (elementos[0].equals(llistaRegio.get(i).nom)) {
                                while (!nomVeina.equals("*")) {
                                    item = s.nextLine();
                                    elementos = item.split(" ");
                                    nomVeina = elementos[0];
                                    if(elementos.length >= 2){
                                        String taxaMob = elementos[1];
                                        if (!taxaMob.isEmpty() && !taxaMob.contains(" ")) {
                                            if (!taxaMob.trim().isEmpty()) {
                                                int taxa = Integer.parseInt(taxaMob.substring(0, taxaMob.length() - 1));
                                                regio = llistaRegio.get(i);
                                                regio.veines.put(nomVeina, Float.valueOf(taxa));
                                            }
                                        }
                                    }
                                    if(nomVeina.equals("*")) i++;
                                }
                            }
                        }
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

        return llistaRegio;
    }

}


